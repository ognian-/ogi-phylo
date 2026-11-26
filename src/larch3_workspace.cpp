#include <ogi_phylo/larch3_workspace.hpp>
#include <ogi_phylo/larch3_grammar_union_trace.hpp>
#include <ogi_phylo/sampling.hpp>
#include <ogi_phylo/sampling_view.hpp>
#include <ogi_phylo/anchored_retained_session.hpp>
#include <ogi/owned_object_array.hpp>
#include <ogi/sort.hpp>
#include "larch3_workspace_detail.hpp"
#include "spr_publication.hpp"
#include "larch3_productive_checkpoint.hpp"

namespace ogi_phylo::larch3 {
namespace {
bool valid_name(const char* name) noexcept {
  if (!name || !*name) return false;
  const auto letter = [](unsigned char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; };
  if (!letter(static_cast<unsigned char>(*name))) return false;
  size_t size{};
  for (; name[size]; ++size)
    if (size >= 63 || (!letter(static_cast<unsigned char>(name[size])) && !(name[size] >= '0' && name[size] <= '9'))) return false;
  return true;
}
bool add(uint64_t& value, uint64_t increment) noexcept {
  return checked_add(value, increment, value);
}
bool valid_genome_access(fitch_genome_access access) noexcept {
  return access == fitch_genome_access::point || access == fitch_genome_access::stream ||
         access == fitch_genome_access::stream_events || access == fitch_genome_access::stream_bulk;
}
bool valid_emission(fitch_emission emission) noexcept {
  return emission == fitch_emission::two_pass || emission == fitch_emission::transition_journal;
}
bool valid_radius_scoring(working_fitch_scoring scoring) noexcept {
  return scoring == working_fitch_scoring::full_tree || scoring == working_fitch_scoring::affected_ancestors;
}
bool weighted_domain(uint64_t baseline, uint64_t score, const weighted_collect_options& options) noexcept {
  if (options.all_scored) return true;
  if (score >= baseline) return options.delta_ceiling >= 0 && score-baseline <= uint64_t(options.delta_ceiling);
  if (options.delta_ceiling >= 0) return true;
  const auto magnitude = uint64_t(-(options.delta_ceiling+1))+1;
  return baseline-score >= magnitude;
}
bool valid_weighted_policy(const weighted_collect_options& options) noexcept {
  if (options.cost_policy==weighted_cost_policy::explicit_coefficients) return true;
  return options.cost_policy==weighted_cost_policy::reference_nodes &&
    options.parsimony_coefficient>=0 && options.novelty_coefficient>=0 &&
    !options.all_scored && options.delta_ceiling==(options.novelty_coefficient ? 0 : -1);
}
int32_t weighted_node_coefficient(const weighted_collect_options& options) noexcept {
  return options.cost_policy==weighted_cost_policy::reference_nodes
    ? -options.novelty_coefficient : options.novelty_coefficient;
}
bool weighted_admitted(int64_t cost,const weighted_collect_options& options) noexcept {
  return options.cost_policy==weighted_cost_policy::reference_nodes ? cost<=0 : cost<0;
}
bool weighted_less(const resident_weighted_recipe& a,const resident_weighted_recipe& b) noexcept {
  return a.cost != b.cost ? a.cost < b.cost : a.move.src != b.move.src ? a.move.src < b.move.src
    : a.move.dst != b.move.dst ? a.move.dst < b.move.dst : a.move.candidate_index < b.move.candidate_index;
}
bool retain_weighted_recipe(resident_weighted_recipe* rows,uint64_t capacity,uint64_t& count,
    const resident_weighted_recipe& recipe,uint64_t row,error& err) noexcept {
  if(capacity>__SIZE_MAX__||count>__SIZE_MAX__)
    return fail(err,errc::overflow,row,"weighted recipe selection extent overflows");
  const auto inserted=ogi::try_insert_bounded_sorted(rows,size_t(capacity),size_t(count),recipe,weighted_less);
  if(!inserted)return fail(err,inserted.error()==ogi::resource_errc::arithmetic_overflow?errc::overflow:errc::invalid_graph,
    row,"weighted recipe selection storage is invalid");
  count=inserted->count;return true;
}
bool raw_score_less(const radius_spr_rank& a,const radius_spr_rank& b) noexcept {
  return a.score != b.score ? a.score < b.score : a.src != b.src ? a.src < b.src
    : a.dst != b.dst ? a.dst < b.dst : a.candidate_index < b.candidate_index;
}
bool selected_depth(const graph& source, memory_budget& controller, uint64_t& maximum, error& err) noexcept {
  buffer<uint64_t> depths{controller,true};
  if (source.nodes.size() > __SIZE_MAX__ || !depths.resize(size_t(source.nodes.size()),err)) return false;
  maximum = 0;
  for (uint64_t order = 0; order < source.topological.size(); ++order) {
    const auto id = source.topological[order]; if (id == source.root) continue;
    const auto& node = source.nodes[id]; const auto parent = source.edges[source.incoming[node.incoming_begin]].parent;
    if (parent != source.root && !checked_add(depths[size_t(parent)],1,depths[size_t(id)]))
      return fail(err,errc::overflow,id,"selected TREE depth overflows");
    if (depths[size_t(id)] > maximum) maximum = depths[size_t(id)];
  }
  return true;
}
// The committed WORK links, not original IDs/topological order, define the
// endpoint. Walk active children and return through parent/sibling links;
// historical trial slots require neither a bitmap nor any scratch allocation.
bool working_depth(const working_tree& tree, uint64_t& maximum, error& err) noexcept {
  if (!tree.usable() || tree.trial_pending())
    return fail(err,errc::invalid_graph,0,"endpoint depth requires a usable resolved WORK owner");
  const auto nodes = tree.node_slots(), edges = tree.edge_slots();
  const auto live_nodes = tree.live_node_count(), live_edges = tree.live_edge_count();
  const auto ua = tree.root();
  if (live_nodes < 2 || live_edges != live_nodes-1 || ua >= nodes)
    return fail(err,errc::invalid_graph,ua,"endpoint depth has invalid live topology bounds");
  const auto& boundary = tree.node_at(ua);
  if (!boundary.active || boundary.kind != node_kind::ua || boundary.parent_edge != spr_no_id ||
      boundary.child_count != 1 || boundary.first_child >= edges || boundary.first_child != boundary.last_child)
    return fail(err,errc::invalid_graph,ua,"endpoint depth has an invalid UA edge");
  const auto& inherited = tree.edge_at(boundary.first_child);
  const auto root = inherited.child;
  if (!inherited.active || inherited.parent != ua || root >= nodes || root == ua ||
      inherited.previous != spr_no_id || inherited.next != spr_no_id ||
      tree.node_at(root).parent_edge != boundary.first_child)
    return fail(err,errc::invalid_graph,root,"endpoint depth has an invalid real root");
  uint64_t current = root, depth{}, result{}, visited{}, checked_edges{};
  for (;;) {
    if (++visited > live_nodes-1)
      return fail(err,errc::invalid_graph,current,"endpoint depth exceeds the active node inventory");
    const auto& node = tree.node_at(current);
    if (!node.active || (node.kind != node_kind::leaf && node.kind != node_kind::inner) ||
        (node.kind == node_kind::leaf && node.child_count) ||
        (node.kind == node_kind::inner && node.child_count < 2))
      return fail(err,errc::invalid_graph,current,"endpoint depth encountered an invalid active node");
    if (depth > result) result = depth;
    uint64_t count{}, previous = spr_no_id;
    for (auto edge = node.first_child; edge != spr_no_id;) {
      if (edge >= edges || ++checked_edges > live_edges-1)
        return fail(err,errc::invalid_graph,edge,"endpoint depth exceeds the active edge inventory");
      const auto& link = tree.edge_at(edge);
      if (!link.active || link.parent != current || link.previous != previous || link.child >= nodes ||
          !tree.node_at(link.child).active || tree.node_at(link.child).parent_edge != edge)
        return fail(err,errc::invalid_graph,edge,"endpoint depth encountered invalid child links");
      ++count; previous = edge; edge = link.next;
    }
    if (count != node.child_count || previous != node.last_child)
      return fail(err,errc::invalid_graph,current,"endpoint depth child count differs from its links");
    if (node.first_child != spr_no_id) {
      if (!checked_add(depth,1,depth))
        return fail(err,errc::overflow,current,"endpoint depth overflows");
      current = tree.edge_at(node.first_child).child;
      continue;
    }
    for (;;) {
      if (current == root) {
        if (visited != live_nodes-1 || checked_edges != live_edges-1)
          return fail(err,errc::invalid_graph,root,"endpoint depth cannot reach every active node");
        maximum = result; return true;
      }
      const auto& link = tree.edge_at(tree.node_at(current).parent_edge);
      if (link.next != spr_no_id) { current = tree.edge_at(link.next).child; break; }
      if (!depth) return fail(err,errc::invalid_graph,current,"endpoint depth ascended above the real root");
      current = link.parent; --depth;
    }
  }
}
void retire_work(resident_retired_work_totals& total, const spr_metrics& value) noexcept {
  const auto add_counter = [](uint64_t& a,uint64_t b) { if (!add(a,b)) a = __UINT64_MAX__; };
  add_counter(total.generations,1); add_counter(total.attempted,value.attempted);
  add_counter(total.accepted,value.accepted); add_counter(total.rejected,value.rejected);
  add_counter(total.trial_started,value.trial_started); add_counter(total.trial_committed,value.trial_committed);
  add_counter(total.trial_rolled_back,value.trial_rolled_back);
  add_counter(total.node_slots,value.node_slots); add_counter(total.edge_slots,value.edge_slots);
}
// Concrete shared snapshot/validation/objective-DP leaf. The caller owns graph/plan
// lifetimes; sampling may follow, or an objective-only observer may retire them.
bool prepare_current_source(merge_dag& merger, graph& current, minimum_mutation_plan& plan,
    const workspace_options& options, memory_budget& source, memory_budget& controller,
    resident_feedback_snapshot& snapshot, minimum_mutation_report& preparation,
    bool& was_cancelled, error& err, const char* cancellation_message,
    minimum_sampling_policy sampling_policy = minimum_sampling_policy::local_edges,
    tree_sampling_domain sampling_domain = tree_sampling_domain::minimum_records,
    minimum_edge_weight_plan* weight_plan = nullptr,
    minimum_edge_weight_report* weight_preparation = nullptr,
    rf_sampling_plan* rf_plan = nullptr, rf_sampling_report* rf_preparation = nullptr,
    mutation_record_root_policy root_policy = mutation_record_root_policy::include_ua) noexcept {
  const auto cancelled = [&]() noexcept {
    if (!options.cancellation.stop_requested()) return false;
    was_cancelled = true; fail(err,errc::unsupported,0,cancellation_message); return true;
  };
  const load_options source_options{.memory=&source,.storage=options.storage,.workers=1,
    .max_nodes=options.max_nodes,.max_edges=options.max_edges};
  snapshot.attempted = true; auto started = clock_ns();
  snapshot.complete = merger.snapshot_prepared(current,source_options,snapshot.plan,err);
  snapshot.snapshot_ns = clock_ns()-started;
  if (!snapshot.complete || cancelled()) return false;
  snapshot.nodes = current.nodes.size(); snapshot.edges = current.edges.size();
  snapshot.mutations = current.mutations.size(); snapshot.alleles = current.alleles.size();
  started = clock_ns(); snapshot.validated = validate_semantics(current,source_options,err,&snapshot.validation);
  snapshot.validation_ns = clock_ns()-started;
  if (!snapshot.validated || cancelled()) return false;
  auto preparation_options = source_options; preparation_options.memory = &controller;
  preparation_options.root_boundary = {&current.genome_storage,current.nodes[current.root].genome};
  if (sampling_domain == tree_sampling_domain::minimum_edge_weight) {
    if (!weight_plan || !weight_preparation)
      return fail(err,errc::invalid_graph,0,"CURRENT edge-weight preparation needs its dedicated plan and report");
    const bool prepared = weight_plan->initialize(current,preparation_options,sampling_policy,
      *weight_preparation,err,options.cancellation);
    was_cancelled = was_cancelled || weight_preparation->cancelled;
    return prepared;
  }
  if (sampling_domain == tree_sampling_domain::minimum_rf_sum || sampling_domain == tree_sampling_domain::maximum_rf_sum) {
    if (!rf_plan || !rf_preparation)
      return fail(err,errc::invalid_graph,0,"CURRENT RF preparation needs its dedicated plan and report");
    const auto objective = sampling_domain == tree_sampling_domain::maximum_rf_sum
      ? rf_sampling_objective::maximum_sum : rf_sampling_objective::minimum_sum;
    const bool prepared = rf_plan->initialize(current,preparation_options,objective,sampling_policy,
      *rf_preparation,err,options.cancellation);
    was_cancelled = was_cancelled || rf_preparation->cancelled;
    return prepared;
  }
  const bool prepared = sampling_domain == tree_sampling_domain::all_uniform
    ? plan.initialize(current,preparation_options,root_policy,sampling_policy,tree_count_scope::all,preparation,err,options.cancellation)
    : plan.initialize(current,preparation_options,root_policy,sampling_policy,preparation,err,options.cancellation);
  was_cancelled = was_cancelled || preparation.cancelled;
  return prepared;
}
bool run_reservation(const workspace_options& o, uint64_t& result) noexcept {
  uint64_t slot{};
  if (!checked_add(o.seed_bytes, o.working_bytes, slot) || !add(slot, o.score_bytes) ||
      !checked_mul(slot, 4, result) || !add(result, o.controller_bytes) ||
      !add(result, o.merge_bytes) || !add(result, o.output_bytes)) return false;
  return true;
}
resident_fitch_budget fitch_budget(const memory_budget& memory) noexcept {
  return {memory.limit(), memory.current(), memory.peak(), memory.scratch_peak(),
          memory.allocation_count(), memory.tracked_copy_bytes()};
}
resident_sample_budget sample_budget(const memory_budget& memory) noexcept {
  return {memory.limit(), memory.current(), memory.peak(), memory.scratch_peak(),
          memory.allocation_count(), memory.tracked_copy_bytes()};
}
resident_spr_budget spr_budget(const memory_budget& memory) noexcept {
  return {memory.limit(), memory.current(), memory.peak(), memory.scratch_peak(),
          memory.allocation_count(), memory.tracked_copy_bytes()};
}
// Only cached serial radius scans acquire these SCORE owners. Full scans keep
// the existing OUTPUT scratch, while parallel scans use their own lane group.
class radius_score_rows {
  memory_budget rows_[4];
 public:
  radius_score_rows(size_t count,uint64_t limit) noexcept
      : rows_{memory_budget{count?limit:0},memory_budget{count>1?limit:0},
              memory_budget{count>2?limit:0},memory_budget{count>3?limit:0}} {}
  memory_budget* scratch(size_t row,memory_budget* fallback,bool indexed=true) noexcept {
    return indexed && rows_[row].limit()?rows_+row:fallback;
  }
  resident_spr_budget observation(size_t row) const noexcept { return spr_budget(rows_[row]); }
};
resident_validation_budget validation_budget(const memory_budget& memory) noexcept {
  return {memory.limit(), memory.current(), memory.peak(), memory.scratch_peak(),
          memory.allocation_count(), memory.tracked_copy_bytes()};
}
struct resident_sample_timer {
  uint64_t& total;
  uint64_t started{clock_ns()};
  ~resident_sample_timer() { total = clock_ns() - started; }
};
// Concrete search policies share staging/publication, not report
// meanings. These TU-local references expose only their identical neutral
// observations; random journals/RNG and radius completeness stay in their
// respective leaf reports. No second report or owner is allocated.
struct spr_job_observation {
  object_handle& source;
  uint64_t& id;
  bool& initialized;
  sampling_job_status& status;
  sampling_job_status& search_status;
  sampling_job_status& publication_status;
  errc& problem;
  uint64_t& problem_offset;
  spr_metrics& working;
  compact_snapshot_metrics& compact;
  fitch_metrics& reassignment;
  fitch_validation_metrics& validation;
  resident_spr_budget& working_budget;
  resident_spr_budget& output_budget;
  uint64_t& prepare_ns;
  uint64_t& search_ns;
  uint64_t& publication_ns;
  template<class Job> explicit spr_job_observation(Job& j) noexcept
    : source{j.source}, id{j.id}, initialized{j.initialized}, status{j.status},
      search_status{j.search_status}, publication_status{j.publication_status},
      problem{j.problem}, problem_offset{j.problem_offset}, working{j.working},
      compact{j.compact}, reassignment{j.reassignment}, validation{j.validation},
      working_budget{j.working_budget}, output_budget{j.output_budget},
      prepare_ns{j.prepare_ns}, search_ns{j.search_ns}, publication_ns{j.publication_ns} {}
};
struct spr_flow_observation {
  uint64_t& published;
  uint64_t& reserved_bytes;
  uint64_t& prepare_ns;
  uint64_t& total_ns;
  bool& cancelled;
  sampling_batch_metrics& runtime;
  sampling_spr_batch_metrics& search;
  sampling_spr_batch_metrics& publication;
  resident_spr_budget& controller;
  spr_job_observation jobs[4];
  template<class Report> explicit spr_flow_observation(Report& r) noexcept
    : published{r.published}, reserved_bytes{r.reserved_bytes}, prepare_ns{r.prepare_ns},
      total_ns{r.total_ns}, cancelled{r.cancelled}, runtime{r.runtime}, search{r.search},
      publication{r.publication}, controller{r.controller},
      jobs{spr_job_observation{r.jobs[0]}, spr_job_observation{r.jobs[1]},
           spr_job_observation{r.jobs[2]}, spr_job_observation{r.jobs[3]}} {}
};
struct spr_minimum_observation {
  minimum_mutation_report& preparation;
  sampling_batch_metrics& sampling;
  uint64_t& sample_seed;
  uint64_t& source_prepare_ns;
  uint64_t& sampling_ns;
  uint64_t& native_source_current_bytes;
  uint64_t& native_controller_current_bytes;
  uint64_t& search_source_current_bytes;
  uint64_t& search_controller_current_bytes;
  uint64_t& publication_source_current_bytes;
  uint64_t& publication_controller_current_bytes;
  resident_minimum_spr_view_report (&views)[4];
  template<class Report> explicit spr_minimum_observation(Report& r) noexcept
    : preparation{r.preparation}, sampling{r.sampling}, sample_seed{r.sample_seed},
      source_prepare_ns{r.source_prepare_ns}, sampling_ns{r.sampling_ns},
      native_source_current_bytes{r.native_source_current_bytes},
      native_controller_current_bytes{r.native_controller_current_bytes},
      search_source_current_bytes{r.search_source_current_bytes},
      search_controller_current_bytes{r.search_controller_current_bytes},
      publication_source_current_bytes{r.publication_source_current_bytes},
      publication_controller_current_bytes{r.publication_controller_current_bytes}, views{r.views} {}
};
// The two private feedback producers share ownership, not search semantics.
struct feedback_observation {
  object_handle& source; object_handle& result;
  uint64_t& sample_seed; uint64_t& count; uint64_t& radius; uint64_t& pair_cap; uint64_t& rounds;
  uint64_t& attempted_rounds; uint64_t& completed_rounds; uint64_t& reserved_bytes;
  bool& initialized; bool& base_attempted; bool& base_added; bool& published; bool& cancelled;
  errc& problem; uint64_t& problem_offset;
  uint64_t& initialize_ns; uint64_t& base_add_ns; uint64_t& total_ns;
  resident_feedback_snapshot& initial; merge_metrics& merge;
  resident_spr_budget& controller; resident_spr_budget (&working)[4];
  resident_spr_budget (&assigned)[4]; resident_spr_budget& merger; resident_spr_budget& output;
  template<class Report> explicit feedback_observation(Report& r) noexcept
    : source{r.source}, result{r.result}, sample_seed{r.sample_seed}, count{r.count}, radius{r.radius},
      pair_cap{r.pair_cap}, rounds{r.rounds}, attempted_rounds{r.attempted_rounds},
      completed_rounds{r.completed_rounds}, reserved_bytes{r.reserved_bytes}, initialized{r.initialized},
      base_attempted{r.base_attempted}, base_added{r.base_added}, published{r.published}, cancelled{r.cancelled},
      problem{r.problem}, problem_offset{r.problem_offset}, initialize_ns{r.initialize_ns},
      base_add_ns{r.base_add_ns}, total_ns{r.total_ns}, initial{r.initial}, merge{r.merge},
      controller{r.controller}, working{r.working}, assigned{r.assigned}, merger{r.merger}, output{r.output} {}
};
// A retained call and a private round copy the same collection work, without
// inventing a round, result owner or publication for the retained operation.
struct collect_step_observation {
  uint64_t& baseline_added; uint64_t& alternatives_added;
  sampling_spr_batch_metrics& baseline_batch;
  uint64_t& baseline_source_current_bytes; uint64_t& baseline_controller_current_bytes;
  resident_feedback_assignment (&baseline)[4];
  resident_collect_rank_report (&rank)[4];
  template<class Report> explicit collect_step_observation(Report& r) noexcept
    : baseline_added{r.baseline_added}, alternatives_added{r.alternatives_added},
      baseline_batch{r.baseline_batch}, baseline_source_current_bytes{r.baseline_source_current_bytes},
      baseline_controller_current_bytes{r.baseline_controller_current_bytes}, baseline{r.baseline}, rank{r.rank} {}
};
// The same unbounded replay journal has compact aggregate/LAST observations
// for complete-source and explicit-fragment producers, without copied rows per CAP.
struct all_collect_observation {
  uint64_t& baseline_added; uint64_t& alternatives_added;
  uint64_t (&alternatives_added_per_row)[4];
  uint64_t& replay_batches_attempted; uint64_t& replay_batches_verified; uint64_t& replay_batches_completed;
  sampling_spr_batch_metrics& baseline_batch;
  uint64_t& baseline_source_current_bytes; uint64_t& baseline_controller_current_bytes;
  resident_feedback_assignment (&baseline)[4]; resident_collect_rank_report& last;
  template<class Report> explicit all_collect_observation(Report& r) noexcept
    : baseline_added{r.baseline_added}, alternatives_added{r.alternatives_added},
      alternatives_added_per_row{r.alternatives_added_per_row},
      replay_batches_attempted{r.replay_batches_attempted}, replay_batches_verified{r.replay_batches_verified},
      replay_batches_completed{r.replay_batches_completed}, baseline_batch{r.baseline_batch},
      baseline_source_current_bytes{r.baseline_source_current_bytes},
      baseline_controller_current_bytes{r.baseline_controller_current_bytes}, baseline{r.baseline}, last{r.last} {}
};
struct endpoint_step_observation {
  uint64_t& baseline_added; uint64_t& endpoint_eligible; uint64_t& endpoint_added;
  sampling_spr_batch_metrics& baseline_batch;
  uint64_t& baseline_source_current_bytes; uint64_t& baseline_controller_current_bytes;
  resident_feedback_assignment (&baseline)[4]; resident_feedback_assignment (&endpoint)[4];
  template<class Report> explicit endpoint_step_observation(Report& r) noexcept
    : baseline_added{r.baseline_added}, endpoint_eligible{r.endpoint_eligible}, endpoint_added{r.endpoint_added},
      baseline_batch{r.baseline_batch}, baseline_source_current_bytes{r.baseline_source_current_bytes},
      baseline_controller_current_bytes{r.baseline_controller_current_bytes}, baseline{r.baseline}, endpoint{r.endpoint} {}
};
struct retained_work_observation {
  uint64_t& reserved_bytes; bool& attempted; bool& completed; bool& cancelled;
  resident_feedback_snapshot& initial;
  resident_spr_budget& source_budget; resident_spr_budget& controller;
  resident_spr_budget (&working)[4]; resident_spr_budget (&assigned)[4];
  template<class Report> explicit retained_work_observation(Report& r) noexcept
    : reserved_bytes{r.reserved_bytes}, attempted{r.attempted}, completed{r.completed}, cancelled{r.cancelled},
      initial{r.initial}, source_budget{r.source_budget}, controller{r.controller},
      working{r.working}, assigned{r.assigned} {}
};
resident_merge_budget merge_budget(const memory_budget& memory) noexcept {
  return {memory.limit(), memory.current(), memory.peak(), memory.scratch_peak(),
          memory.allocation_count(), memory.tracked_copy_bytes()};
}
struct resident_merge_timer {
  uint64_t& total;
  uint64_t started{clock_ns()};
  ~resident_merge_timer() { total = clock_ns() - started; }
};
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
// Immovable callback context for the complete request-local worker banks below.
// Each array stores its facade by value, so no borrowed caller error escapes an
// allocation call. The controller and this context outlive every owned bank.
class worker_bank_provider {
  memory_budget& controller_;
  error allocation_error_{};
  static void* allocate(void* context,size_t bytes) noexcept {
    auto& self=*static_cast<worker_bank_provider*>(context);
    return self.controller_.allocate(bytes,self.allocation_error_);
  }
  static void release(void* context,void* allocation) noexcept {
    static_cast<worker_bank_provider*>(context)->controller_.deallocate(allocation);
  }
 public:
  explicit worker_bank_provider(memory_budget& controller) noexcept:controller_{controller}{}
  worker_bank_provider(const worker_bank_provider&)=delete;
  worker_bank_provider& operator=(const worker_bank_provider&)=delete;
  worker_bank_provider(worker_bank_provider&&)=delete;
  worker_bank_provider& operator=(worker_bank_provider&&)=delete;
  template<class T> bool prepare(ogi::owned_object_array<T>& bank,size_t count,error& err) noexcept {
    allocation_error_={};
    // The existing owner requests count*sizeof(T)+alignment-1. The controller
    // charges that full padded request and its usual header, without a cap lift.
    const auto prepared=bank.try_allocate(count,{this,allocate,release});
    if(prepared)return true;
    if(allocation_error_.code!=errc::none){err=allocation_error_;return false;}
    return fail(err,prepared.error()==ogi::resource_errc::arithmetic_overflow?errc::overflow:errc::invalid_graph,
      count,"worker owner-bank storage cannot be prepared");
  }
  template<class T,class... Args> static bool construct(ogi::owned_object_array<T>& bank,
      error& err,Args&&... args) noexcept {
    if(bank.try_emplace_back(static_cast<Args&&>(args)...))return true;
    return fail(err,errc::invalid_graph,bank.size(),"worker owner-bank constructed prefix exceeds capacity");
  }
};
// Request-local budgets persist; auxiliary WORK borrowers retire after EVERY
// joined row, before another row or selected-source generation can replace it.
class parallel_scan_group {
  struct budgets {
    memory_budget working, scoring;
    budgets(uint64_t w,uint64_t s) noexcept : working{w},scoring{s} {}
  };
  worker_bank_provider storage_;
  const workspace_options& options_;
  resident_parallel_scan_report* report_{};
  size_t count_{};
  ogi::owned_object_array<budgets> budgets_;
  ogi::owned_object_array<working_tree> working_;
  ogi::owned_object_array<radius_spr_parallel_lane> lanes_;
  static void sum(uint64_t& a,uint64_t b) noexcept { if (!add(a,b)) a=__UINT64_MAX__; }
  void destroy_work() noexcept {working_.clear();}
  bool initialize(error& err) noexcept {
    if (lanes_.size()==count_) return true;
    if (!storage_.prepare(budgets_,count_,err)) return false;
    while (budgets_.size()<count_)
      if(!storage_.construct(budgets_,err,options_.working_bytes,options_.score_bytes))return false;
    if (!storage_.prepare(working_,count_,err)) return false;
    if (!storage_.prepare(lanes_,count_,err)) return false;
    while (lanes_.size()<count_)
      if(!storage_.construct(lanes_,err))return false;
    return true;
  }
 public:
  parallel_scan_group(memory_budget& controller,const workspace_options& options,
      resident_merger_auto_best_report* weighted) noexcept : storage_{controller},options_{options} {
    if (weighted && weighted->operation.scan_lanes>1) {
      report_=&weighted->parallel; count_=size_t(weighted->operation.scan_lanes);
      report_->lanes=count_; report_->lane_reserved_bytes=uint64_t(count_)*(options.working_bytes+options.score_bytes);
    }
  }
  parallel_scan_group(const parallel_scan_group&)=delete;
  parallel_scan_group& operator=(const parallel_scan_group&)=delete;
  parallel_scan_group(parallel_scan_group&&)=delete;
  parallel_scan_group& operator=(parallel_scan_group&&)=delete;
  ~parallel_scan_group();
  bool run(sampling_executor&,const graph&,radius_spr_collect_job&,size_t row,
           uint64_t stage,uint64_t generation,sampling_spr_batch_metrics&,error&) noexcept;
};
parallel_scan_group::~parallel_scan_group() {
  if (!report_) return;
  if (!budgets_.capacity() && !working_.capacity() && !lanes_.capacity()) return;
  const auto began=clock_ns(); destroy_work();
  for (size_t i=0;i<budgets_.size();++i) {
    const auto account=[&](resident_parallel_budget_totals& out,const memory_budget& owner) noexcept {
      ++out.owners; sum(out.limit_bytes,owner.limit()); sum(out.current_bytes,owner.current());
      sum(out.peak_upper_bound_bytes,owner.peak()); sum(out.scratch_peak_upper_bound_bytes,owner.scratch_peak());
      sum(out.allocations,owner.allocation_count()); sum(out.tracked_copy_bytes,owner.tracked_copy_bytes());
    };
    account(report_->working,budgets_[i].working); account(report_->scoring,budgets_[i].scoring);
  }
  // Report in ascending lane order after joined WORK drainage. The generic
  // owners then retire their prefixes in reverse order, before their provider.
  lanes_.reset();working_.reset();budgets_.reset();
  sum(report_->total_ns,clock_ns()-began);
}
bool parallel_scan_group::run(sampling_executor& executor,const graph& source,
    radius_spr_collect_job& target,size_t row,uint64_t stage,uint64_t generation,
    sampling_spr_batch_metrics& batch,error& err) noexcept {
  const auto began=clock_ns();
  batch={};
  if (!initialize(err)) {
    target.status=sampling_job_status::failed; target.problem=err;
    sum(report_->total_ns,clock_ns()-began); return false;
  }
  while (working_.size()<count_) {
    const auto index=working_.size();
    if(!storage_.construct(working_,err)){target.status=sampling_job_status::failed;target.problem=err;
      destroy_work();sum(report_->total_ns,clock_ns()-began);return false;}
    auto& lane=lanes_[index]; lane={}; lane.working=working_.data()+index;
    lane.working_memory=&budgets_[index].working; lane.memory=&budgets_[index].scoring;
  }
  radius_spr_parallel_job job{};
  job.id=target.id; job.source=&source; job.options=target.options; job.options.memory=nullptr;
  job.options.root_boundary={&source.genome_storage,source.nodes[source.root].genome};
  job.algorithm=target.algorithm;
  job.operation={target.operation.radius,target.operation.pair_cap,target.operation.scoring};
  job.max_moves=0; job.mode=radius_spr_collect_mode::all_profitable; job.leaf_access=target.leaf_access;
  job.lanes=lanes_.data(); job.lane_count=count_; job.candidates=target.candidates;
  job.candidate_capacity=target.candidate_capacity; job.ranks=target.ranks; job.rank_capacity=target.rank_capacity;
  ++report_->attempted_scans; report_->last_row=row; report_->last_stage=stage; report_->last_generation=generation;
  const bool complete=executor.run_radius_spr_parallel(job,batch,err);
  report_->last=job.report; report_->last_batch=batch;
  if (complete) ++report_->completed_scans;
  sum(report_->initialized_lanes,job.report.initialized_lanes);
  sum(report_->submitted,batch.submitted); sum(report_->succeeded,batch.succeeded);
  sum(report_->failed,batch.failed); sum(report_->cancelled,batch.cancelled);
  sum(report_->pairs,job.report.scan.pairs); sum(report_->scored_pairs,job.report.scan.scored_pairs);
  sum(report_->query_count,job.report.scan.query_count); sum(report_->initialize_ns,job.report.initialize_ns);
  sum(report_->enumeration_ns,job.report.enumeration_ns); sum(report_->score_ns,job.report.scan.scan_ns);
  if (!complete && err.code==errc::none)
    fail(err,errc::invalid_graph,row,"internal parallel scan binding rejected before diagnostics");
  target.report=job.report.scan;
  target.status=complete?sampling_job_status::succeeded:job.report.scan.cancelled
    ?sampling_job_status::cancelled:sampling_job_status::failed;
  target.problem=complete?error{}:err;
  destroy_work(); // Includes failed siblings before any source refresh.
  sum(report_->total_ns,clock_ns()-began);
  return complete;
}

// Independent assignment and structural preparation reuse these lanes in
// sequence. Final fanout also runs dense SCAN WORK/SCORE here, retiring it
// before assignment. QUERY and MERGE remain coordinator work; all borrowers
// retire before source refresh.
struct evaluation_wave_recipe {
  const graph* source{};
  load_options options{};
  fitch_options algorithm{};
  radius_spr_rank move{};
  uint64_t row{}, source_id{}, generation{}, rank{}, native_pairs{}, selected_count{};
  // Compact endpoint SOURCE coordinates differ from logical evolved WORK IDs.
  // Ordinary recipes leave these sentinels and retain their original inputs.
  uint64_t physical_src{__UINT64_MAX__}, physical_dst{__UINT64_MAX__};
};
void sum_walk_execution(radius_spr_walk_trajectory_metrics& total,
    const radius_spr_walk_trajectory_metrics& value) noexcept {
  const auto sum=[](uint64_t& a,uint64_t b){if(!add(a,b))a=__UINT64_MAX__;};
  sum(total.scan_calls,value.scan_calls);sum(total.refresh_attempted,value.refresh_attempted);
  sum(total.refresh_completed,value.refresh_completed);sum(total.submitted,value.submitted);
  sum(total.succeeded,value.succeeded);sum(total.failed,value.failed);sum(total.cancelled,value.cancelled);
  sum(total.scan_ns,value.scan_ns);sum(total.refresh_ns,value.refresh_ns);sum(total.total_ns,value.total_ns);
  sum(total.refresh_allocations,value.refresh_allocations);sum(total.refresh_copy_bytes,value.refresh_copy_bytes);
  if(value.workers_requested>total.workers_requested)total.workers_requested=value.workers_requested;
  if(value.workers_used>total.workers_used)total.workers_used=value.workers_used;
  if(value.aggregate_reserved_bytes>total.aggregate_reserved_bytes)total.aggregate_reserved_bytes=value.aggregate_reserved_bytes;
  if(value.refresh_remap_bytes>total.refresh_remap_bytes)total.refresh_remap_bytes=value.refresh_remap_bytes;
}
resident_walk_packet_metrics packet_metrics(const radius_spr_walk_uniform_packet_metrics& p,
    uint64_t logical) noexcept {
  return {logical,p.scan_packets,p.lookup_attempted,p.lookup_completed,p.lookup_packets,
    p.lookup_pairs,p.lookup_scored_pairs,p.lookup_queries,p.lookup_ns,p.physical_queries};
}
void sum_walk_packets(resident_walk_packet_metrics& a,const resident_walk_packet_metrics& b) noexcept {
  const auto sum=[](uint64_t& x,uint64_t y){if(!add(x,y))x=__UINT64_MAX__;};
  sum(a.logical_queries,b.logical_queries);sum(a.scan_packets,b.scan_packets);
  sum(a.lookup_attempted,b.lookup_attempted);sum(a.lookup_completed,b.lookup_completed);
  sum(a.lookup_packets,b.lookup_packets);sum(a.lookup_pairs,b.lookup_pairs);
  sum(a.lookup_scored_pairs,b.lookup_scored_pairs);sum(a.lookup_queries,b.lookup_queries);
  sum(a.lookup_ns,b.lookup_ns);sum(a.physical_queries,b.physical_queries);
}
resident_walk_cohort_metrics cohort_metrics(const radius_spr_walk_retained_packet_metrics& r,
    working_fitch_scoring scoring,radius_spr_walk_cache_policy policy) noexcept {
  resident_walk_cohort_metrics out{r.forks_attempted,r.forks_completed,r.fork_ns,r.promotions_attempted,r.promotions_completed,r.promoted_lanes,r.promotion_ns};
  auto& c=out.cache;const auto& p=r.cache_preparation;const auto& m=r.cache_maintenance;const auto& w=m.work;
  c.calls=1;c.scoring=scoring;c.policy=policy;c.build_attempts=r.cache_build_attempts;c.builds=r.cache_builds;c.reuses=r.cache_reuses;
  c.promotion_attempts=r.cache_promotion_attempts;c.promotions=r.cache_promotions;
  c.prepared_nodes=p.active_nodes;c.active_sites=p.active_sites;c.mask_cells=p.mask_cells;c.mask_bytes=p.mask_bytes;
  c.workspace_bytes=p.workspace_bytes>w.workspace_bytes?p.workspace_bytes:w.workspace_bytes;
  c.baseline_node_site_cells=p.baseline_node_site_cells;c.baseline_edge_site_cells=p.baseline_edge_site_cells;c.prepare_ns=p.prepare_ns;
  c.dirty_nodes=w.affected_nodes;c.node_site_cells=w.node_site_cells;c.edge_site_cells=w.edge_site_cells;c.mask_write_bytes=m.mask_write_bytes;
  c.parent_writes=m.parent_writes;c.appended_rows=m.appended_rows;c.reused_rows=m.reused_rows;c.maintenance_ns=w.query_ns;
  return out;
}
void sum_walk_cohort(resident_walk_cohort_metrics& a,const resident_walk_cohort_metrics& b) noexcept {
  const auto sum=[](uint64_t& x,uint64_t y){if(!add(x,y))x=__UINT64_MAX__;};
  sum(a.forks_attempted,b.forks_attempted);sum(a.forks_completed,b.forks_completed);sum(a.fork_ns,b.fork_ns);
  sum(a.promotions_attempted,b.promotions_attempted);sum(a.promotions_completed,b.promotions_completed);
  sum(a.promoted_lanes,b.promoted_lanes);sum(a.promotion_ns,b.promotion_ns);
  auto& x=a.cache;const auto& y=b.cache;
  if(!x.calls&&y.calls){x.scoring=y.scoring;x.policy=y.policy;}
  uint64_t resident_walk_cache_metrics::* const sums[]{&resident_walk_cache_metrics::calls,
    &resident_walk_cache_metrics::build_attempts,&resident_walk_cache_metrics::builds,&resident_walk_cache_metrics::reuses,
    &resident_walk_cache_metrics::promotion_attempts,&resident_walk_cache_metrics::promotions,
    &resident_walk_cache_metrics::baseline_node_site_cells,&resident_walk_cache_metrics::baseline_edge_site_cells,&resident_walk_cache_metrics::prepare_ns,
    &resident_walk_cache_metrics::dirty_nodes,&resident_walk_cache_metrics::node_site_cells,&resident_walk_cache_metrics::edge_site_cells,
    &resident_walk_cache_metrics::mask_write_bytes,&resident_walk_cache_metrics::parent_writes,&resident_walk_cache_metrics::appended_rows,
    &resident_walk_cache_metrics::reused_rows,&resident_walk_cache_metrics::maintenance_ns};
  for(const auto field:sums)sum(x.*field,y.*field);
  uint64_t resident_walk_cache_metrics::* const maxima[]{&resident_walk_cache_metrics::prepared_nodes,&resident_walk_cache_metrics::active_sites,
    &resident_walk_cache_metrics::mask_cells,&resident_walk_cache_metrics::mask_bytes,&resident_walk_cache_metrics::workspace_bytes};
  for(const auto field:maxima)if(y.*field>x.*field)x.*field=y.*field;
}
void sum_spr_batch(sampling_spr_batch_metrics& total,const sampling_spr_batch_metrics& value) noexcept {
  const auto sum=[](uint64_t& a,uint64_t b){if(!add(a,b))a=__UINT64_MAX__;};
  total.started=total.started||value.started;
  if(value.workers_requested>total.workers_requested)total.workers_requested=value.workers_requested;
  if(value.workers_used>total.workers_used)total.workers_used=value.workers_used;
  if(value.aggregate_reserved_bytes>total.aggregate_reserved_bytes)total.aggregate_reserved_bytes=value.aggregate_reserved_bytes;
  sum(total.submitted,value.submitted);sum(total.succeeded,value.succeeded);
  sum(total.failed,value.failed);sum(total.cancelled,value.cancelled);sum(total.total_ns,value.total_ns);
}
class evaluation_wave_group {
  struct lane {
    memory_budget working_memory, assigned_memory;
    working_tree working{};
    graph projection{}, output{};
    working_fitch_job job{};
    spr_trial_token token{};
    bool pending{};
    merge_preparation preparation{};
    lane(uint64_t work,uint64_t assigned) noexcept : working_memory{work},assigned_memory{assigned} {}
  };
  worker_bank_provider storage_;
  uint64_t work_bytes_{}, output_bytes_{};
  resident_parallel_evaluation_report* report_{};
  resident_parallel_evaluation_report* history_{};
  ogi::owned_object_array<lane> lanes_;
  size_t count_{}, used_{};
  fanout_materialization_options scan_options_{};
  static void sum(uint64_t& total,uint64_t value) noexcept { if (!add(total,value)) total=__UINT64_MAX__; }
  bool initialize(error& err) noexcept {
    if (lanes_.size()==count_) return true;
    if (!storage_.prepare(lanes_,count_,err)) return false;
    while (lanes_.size()<count_)
      if(!storage_.construct(lanes_,err,work_bytes_,output_bytes_))return false;
    return true;
  }
 public:
  evaluation_wave_group(memory_budget& controller,resident_merger_auto_best_report* weighted) noexcept
    : storage_{controller} {
    if (!weighted || weighted->operation.evaluation_lanes==1) return;
    const auto& options=weighted->operation; report_=history_=&weighted->evaluation_waves;
    work_bytes_=options.evaluation_work_bytes; output_bytes_=options.evaluation_output_bytes;
    count_=size_t(options.evaluation_lanes); report_->lanes=count_;
    report_->lane_reserved_bytes=uint64_t(count_)*(work_bytes_+output_bytes_);
  }
  evaluation_wave_group(memory_budget& controller,const fanout_materialization_options& options,
      resident_parallel_evaluation_report* report) noexcept : storage_{controller} {
    scan_options_=options;
    if (!report || options.lanes==1) return;
    report_=history_=report; count_=size_t(options.lanes);
    work_bytes_=options.work_bytes; output_bytes_=options.output_bytes;
    report_->lanes=count_; report_->lane_reserved_bytes=uint64_t(count_)*(work_bytes_+output_bytes_);
  }
  evaluation_wave_group(const evaluation_wave_group&)=delete;
  evaluation_wave_group& operator=(const evaluation_wave_group&)=delete;
  evaluation_wave_group(evaluation_wave_group&&)=delete;
  evaluation_wave_group& operator=(evaluation_wave_group&&)=delete;
  void retire() noexcept {
    for (size_t i=0;i<used_;++i) {
      auto& value=lanes_[i]; value.job={};
      value.preparation.~merge_preparation(); ::new(static_cast<void*>(&value.preparation)) merge_preparation{};
      value.output.~graph(); ::new(static_cast<void*>(&value.output)) graph{};
      value.projection.~graph(); ::new(static_cast<void*>(&value.projection)) graph{};
      value.working.~working_tree(); ::new(static_cast<void*>(&value.working)) working_tree{};
      value.pending=false; value.token={};
    }
    used_=0;
  }
  ~evaluation_wave_group() {
    retire();
    if (!history_ || !lanes_.size()) return;
    for (size_t i=0;i<lanes_.size();++i) {
      const auto account=[&](resident_parallel_budget_totals& out,const memory_budget& owner) noexcept {
        ++out.owners; sum(out.limit_bytes,owner.limit()); sum(out.current_bytes,owner.current());
        sum(out.peak_upper_bound_bytes,owner.peak()); sum(out.scratch_peak_upper_bound_bytes,owner.scratch_peak());
        sum(out.allocations,owner.allocation_count()); sum(out.tracked_copy_bytes,owner.tracked_copy_bytes());
      };
      account(history_->working,lanes_[i].working_memory); account(history_->assigned,lanes_[i].assigned_memory);
    }
    lanes_.reset();
  }
  const graph& output(size_t i) const noexcept { return lanes_[i].output; }
  const merge_preparation& preparation(size_t i) const noexcept { return lanes_[i].preparation; }
  const working_fitch_job& job(size_t i) const noexcept { return lanes_[i].job; }
  bool walk(sampling_executor& executor,graph* current,radius_spr_walk_job& target,
      uint64_t score,uint64_t ua,radius_spr_rank* ranks,size_t rank_capacity,
      resident_parallel_walk_report& observed,error& err) noexcept {
    retire(); observed.attempted=true; observed.source_id=target.id;
    if(scan_options_.packet_pairs)target.options.root_boundary=target.working->boundary();
    observed.main_history=target.main_history=radius_spr_walk_main_history::commits_only;
    if(!initialize(err)){target.status=sampling_job_status::failed;target.problem=err;return false;}
    used_=count_;radius_spr_parallel_lane lanes[4]{};
    for(size_t i=0;i<count_;++i){lanes[i].working=&lanes_[i].working;
      lanes[i].working_memory=&lanes_[i].working_memory;lanes[i].memory=&lanes_[i].assigned_memory;}
    // CURRENT occupies MAIN ASSIGNED. The native union explicitly permits
    // WALK SCORE to be this same lane0 SCORE; its LIMIT is counted once.
    struct restore_score{radius_spr_walk_job& job;memory_budget* memory;memory_budget* option;
      ~restore_score(){job.memory=memory;job.options.memory=option;}} restore{target,target.memory,target.options.memory};
    target.memory=&lanes_[0].assigned_memory;target.options.memory=target.memory;
    radius_spr_ranked_packet_job packet{};auto& scan=packet.scan;
    scan.id=target.id;scan.source=scan_options_.packet_pairs?target.working->source():current;scan.logical_work=target.working;
    scan.source_policy=scan_options_.source_policy;
    scan.trial_history=spr_trial_history::reuse_scratch;
    scan.logical_score=score;scan.logical_ua_score=ua;scan.options=target.options;scan.options.memory=nullptr;
    scan.options.root_boundary=scan_options_.packet_pairs?target.working->boundary():
      root_genome_boundary{&current->genome_storage,current->nodes[current->root].genome};
    scan.algorithm=target.algorithm;scan.operation={target.operation.radius,target.operation.pair_cap,target.scoring};
    scan.leaf_access=target.leaf_access;scan.lanes=lanes;scan.lane_count=count_;
    scan.candidates=target.candidates;scan.candidate_capacity=target.candidate_capacity;
    scan.ranks=ranks;scan.rank_capacity=rank_capacity;
    if(scan_options_.packet_pairs){radius_spr_walk_retained_packet_metrics retained{};
      const auto policy=target.scoring==working_fitch_scoring::affected_ancestors?
        radius_spr_walk_cache_policy::incremental:radius_spr_walk_cache_policy::rebuild;
      observed.completed=executor.run_radius_spr_walk_retained_uniform_packets(target,packet,policy,retained,err);
      const auto& execution=retained.execution;observed.execution=execution.trajectory;
      observed.packets=packet_metrics(execution,target.report.query_count);observed.cohort=cohort_metrics(retained,target.scoring,policy);
      observed.last_packets=packet.packets;observed.last_lookup=execution.last_lookup;
    }else{auto refresh=target.options;refresh.memory=current->memory;refresh.root_boundary={};
      observed.completed=executor.run_radius_spr_walk_trajectory(target,scan,*current,refresh,observed.execution,err);}
    observed.last_scan=scan.report;
    for(size_t i=0;i<count_;++i){const auto& lane=lanes[i];auto& out=observed.lanes[i];
      out.begin=lane.begin;out.end=lane.end;out.initialize_ns=lane.initialize_ns;
      out.allocation_delta=lane.allocation_delta;out.copy_delta=lane.copy_delta;
      out.initialized=lane.initialized;out.status=lane.status;
      out.problem=lane.problem.code;out.problem_offset=lane.problem.offset;out.scan=lane.report;
    }
    if(!observed.completed&&err.code==errc::none)
      fail(err,errc::invalid_graph,target.id,"internal parallel WALK binding rejected before diagnostics");
    if(!observed.completed){target.problem=err;
      if(target.status!=sampling_job_status::cancelled)target.status=sampling_job_status::failed;}
    // The native coordinator retired every scan cache/WORK borrow. This same
    // bank may now serve final endpoint SCAN and selected generation/prep.
    retire();return observed.completed;
  }
  bool scan(sampling_executor& executor,const graph& source,const working_tree& logical,
      radius_spr_collect_job& target,uint64_t score,uint64_t ua,
      resident_fanout_scan_report& observed,error& err) noexcept {
    retire(); observed.attempted=true; observed.source_id=target.id;
    if (!initialize(err)) { target.status=sampling_job_status::failed; target.problem=err; return false; }
    used_=count_; radius_spr_parallel_lane lanes[4]{};
    for (size_t i=0;i<count_;++i) {
      lanes[i].working=&lanes_[i].working; lanes[i].working_memory=&lanes_[i].working_memory;
      lanes[i].memory=&lanes_[i].assigned_memory; // OUTPUT is temporary SCORE.
    }
    radius_spr_ranked_packet_job packet{};auto& scan=packet.scan;
    scan.source_policy=scan_options_.source_policy;
    scan.trial_history=spr_trial_history::reuse_scratch;
    scan.id=target.id; scan.source=&source; scan.logical_work=&logical;
    scan.logical_score=score; scan.logical_ua_score=ua;
    scan.options=target.options; scan.options.memory=nullptr;
    scan.options.root_boundary={&source.genome_storage,source.nodes[source.root].genome};
    scan.algorithm=target.algorithm; scan.operation={target.operation.radius,target.operation.pair_cap,target.operation.scoring};
    scan.max_moves=target.operation.max_moves; scan.mode=target.operation.mode; scan.leaf_access=target.leaf_access;
    scan.lanes=lanes; scan.lane_count=count_; scan.candidates=target.candidates; scan.candidate_capacity=target.candidate_capacity;
    scan.ranks=target.ranks; scan.rank_capacity=target.rank_capacity;
    const bool complete=scan_options_.packet_pairs
      ?executor.run_radius_spr_ranked_packets(packet,observed.batch,err)
      :executor.run_radius_spr_parallel(scan,observed.batch,err);
    observed.packets=packet.packets;
    observed.native=scan.report;
    for (size_t i=0;i<count_;++i) {
      const auto& lane=lanes[i]; auto& out=observed.lanes[i];
      out.begin=lane.begin; out.end=lane.end; out.initialize_ns=lane.initialize_ns;
      out.allocation_delta=lane.allocation_delta; out.copy_delta=lane.copy_delta;
      out.initialized=lane.initialized; out.status=lane.status;
      out.problem=lane.problem.code; out.problem_offset=lane.problem.offset; out.scan=lane.report;
    }
    target.report=scan.report.scan; target.status=complete ? sampling_job_status::succeeded
      : scan.report.scan.cancelled ? sampling_job_status::cancelled : sampling_job_status::failed;
    target.problem=complete ? error{} : err;
    // The executor released every shared cache/binding after drain. End all
    // SCAN WORK before generation requests its independent one-trial geometry.
    retire(); return complete;
  }
  bool prepare(sampling_executor& executor,const evaluation_wave_recipe* recipes,
      const bool* proper,size_t size,error& err) noexcept {
    const auto began=clock_ns(); ++report_->preparation_attempted;
    merge_preparation_job jobs[4]{};
    for (size_t i=0;i<size;++i) {
      auto& value=lanes_[i];
      // Keep the completed Fitch observations used by logical LAST, but end
      // every WORK/projection borrower before repurposing that exact budget.
      value.job.input=nullptr; value.job.projection=nullptr; value.job.output=nullptr;
      value.job.options.root_boundary={};
      value.projection.~graph(); ::new(static_cast<void*>(&value.projection)) graph{};
      value.working.~working_tree(); ::new(static_cast<void*>(&value.working)) working_tree{};
      auto& job=jobs[i]; job.id=i; job.source=&value.output; job.output=&value.preparation;
      job.options=recipes[i].options; job.options.memory=&value.working_memory;
      job.options.root_boundary={}; job.options.workers=1;
      job.scope=merge_preparation_scope::structural;
      job.kind=proper[i] ? merge_preparation_kind::anchored_tree : merge_preparation_kind::complete;
    }
    const bool prepared=executor.run_merge_preparation(jobs,size,report_->last_preparation_batch,err);
    const auto& batch=report_->last_preparation_batch;
    sum(report_->preparation_submitted,batch.submitted); sum(report_->preparation_succeeded,batch.succeeded);
    sum(report_->preparation_failed,batch.failed); sum(report_->preparation_cancelled,batch.cancelled);
    for (size_t i=0;i<size;++i) {
      auto& observed=report_->last[i];
      observed.preparation_status=jobs[i].status; observed.preparation=jobs[i].report;
    }
    if (prepared) ++report_->preparation_completed;
    sum(report_->preparation_ns,clock_ns()-began); return prepared;
  }
  bool run(sampling_executor& executor,const evaluation_wave_recipe* recipes,size_t size,
      uint64_t stage,error& err,resident_parallel_evaluation_report* selected=nullptr) noexcept {
    retire(); report_=selected ? selected : history_;
    report_->lanes=count_; // Selected observations reserve no second bank.
    const auto began=clock_ns(); ++report_->attempted;
    report_->last_source_id=recipes[0].source_id; report_->last_row=recipes[0].row;
    report_->last_stage=stage; report_->last_generation=recipes[0].generation;
    report_->last_count=size; report_->last_batch={}; report_->last_preparation_batch={};
    for (auto& observed:report_->last) observed={};
    for (size_t i=0;i<size;++i) {
      auto& lane=report_->last[i]; const auto& recipe=recipes[i];
      lane.row=recipe.row; lane.source_id=recipe.source_id; lane.generation=recipe.generation; lane.rank=recipe.rank;
      lane.native_pairs=recipe.native_pairs;
      lane.selected_count=recipe.selected_count;
      auto& observed=lane.replay; observed.eligible=true; observed.selected=recipe.move;
    }
    bool complete=[&]() noexcept {
      if (!initialize(err)) {
        report_->last[0].replay.problem=err.code; report_->last[0].replay.problem_offset=err.offset;
        return false;
      }
      used_=size;
      for (size_t i=0;i<size;++i) {
        auto& value=lanes_[i]; auto& observed=report_->last[i];
        const auto& recipe=recipes[i]; const auto& source=*recipe.source;
        report_->last_row=recipe.row; report_->last_source_id=recipe.source_id; report_->last_generation=recipe.generation;
        auto options=recipe.options; options.memory=&value.working_memory;
        options.root_boundary={&source.genome_storage,source.nodes[source.root].genome};
        observed.initialized=value.working.initialize(source,options,err,{1});
        if (!observed.initialized) { observed.replay.problem=err.code; observed.replay.problem_offset=err.offset; return false; }
        ++report_->initialized_lanes;
        spr_result move{}; const auto started=clock_ns();
        const auto src=recipe.physical_src==__UINT64_MAX__ ? recipe.move.src : recipe.physical_src;
        const auto dst=recipe.physical_dst==__UINT64_MAX__ ? recipe.move.dst : recipe.physical_dst;
        observed.replay.begun=value.working.begin_trial(src,dst,move,value.token,err);
        observed.replay.begin_ns=clock_ns()-started; value.pending=observed.replay.begun;
        if (!value.pending) { observed.replay.problem=err.code; observed.replay.problem_offset=err.offset; return false; }
        auto& job=value.job; job={};
        // Pool-local identities order failures; source/sample identity and all
        // assignment/tie settings remain those of the original logical row.
        job.id=i; job.input=&value.working; job.memory=&value.assigned_memory;
        job.options=options; job.options.memory=job.memory; job.algorithm=recipe.algorithm;
        job.mode=working_fitch_mode::compact_snapshot; job.leaf_access=working_fitch_leaf_access::point;
        job.projection=&value.projection; job.output=&value.output;
      }
      working_fitch_job jobs[4]{};
      for (size_t i=0;i<size;++i) {
        jobs[i]=lanes_[i].job; report_->last[i].replay.assignment.attempted=true;
      }
      const bool assigned=executor.run_working_fitch(jobs,size,report_->last_batch,err);
      sum(report_->submitted,report_->last_batch.submitted); sum(report_->succeeded,report_->last_batch.succeeded);
      sum(report_->failed,report_->last_batch.failed); sum(report_->cancelled,report_->last_batch.cancelled);
      bool verified=assigned;
      for (size_t i=0;i<size;++i) {
        lanes_[i].job=jobs[i]; const auto& job=jobs[i]; auto& observed=report_->last[i].replay;
        auto& record=observed.assignment;
        record.status=job.status; record.problem=job.problem.code; record.problem_offset=job.problem.offset;
        record.score=job.score; record.ua_score=job.ua_score; record.assignment_ns=job.total_ns;
        record.compact_mutations=job.compact.mutations;
        const auto& output=lanes_[i].output;
        if (output.finalized) {
          record.nodes=output.nodes.size(); record.edges=output.edges.size();
          record.mutations=output.mutations.size(); record.alleles=output.alleles.size();
        }
        record.verified=job.status==sampling_job_status::succeeded &&
          job.score==recipes[i].move.score && job.ua_score==recipes[i].move.ua_score;
        if (record.verified) ++report_->generated;
        else if (job.status==sampling_job_status::succeeded) {
          record.problem=errc::invalid_graph; record.problem_offset=recipes[i].move.candidate_index;
          if (verified) fail(err,record.problem,record.problem_offset,"wave assignment disagrees with native total/UA score");
          verified=false;
        }
        observed.problem=record.problem; observed.problem_offset=record.problem_offset;
      }
      return verified;
    }();
    error original=err;
    // All workers have joined/drained. Resolve every begun token, including
    // successful siblings of a failed assignment, before any query or return.
    for (size_t i=0;i<used_;++i) {
      auto& value=lanes_[i]; auto& observed=report_->last[i];
      if (value.pending) {
        error rollback_error{}; const auto started=clock_ns();
        observed.replay.rolled_back=value.working.rollback_trial(value.token,rollback_error);
        observed.replay.rollback_ns=clock_ns()-started; value.pending=false;
        if (!observed.replay.rolled_back) {
          observed.replay.problem=rollback_error.code; observed.replay.problem_offset=rollback_error.offset;
          if (complete) original=rollback_error;
          complete=false;
        }
      }
      observed.working=value.working.metrics;
    }
    if (complete) ++report_->verified;
    else err=original;
    sum(report_->total_ns,clock_ns()-began); return complete;
  }
};
}

bool weighted_collect_detail::cost(uint64_t baseline, uint64_t candidate, uint64_t novel,
    int32_t parsimony_coefficient, int32_t novelty_coefficient,
    int64_t& delta, int64_t& combined, error& err) noexcept {
  int64_t difference{}, parsimony{}, novelty{}, total{};
  if (candidate >= baseline) {
    const auto magnitude = candidate-baseline;
    if (magnitude > uint64_t(__INT64_MAX__))
      return fail(err,errc::overflow,0,"weighted parsimony delta overflows int64");
    difference = int64_t(magnitude);
  } else {
    const auto magnitude = baseline-candidate;
    constexpr auto minimum_magnitude = uint64_t{1} << 63;
    if (magnitude > minimum_magnitude)
      return fail(err,errc::overflow,0,"weighted parsimony delta overflows int64");
    difference = magnitude == minimum_magnitude ? (-__INT64_MAX__-1) : -int64_t(magnitude);
  }
  const bool negative_novelty = novelty_coefficient < 0;
  const auto coefficient_magnitude = negative_novelty ? uint64_t(-int64_t(novelty_coefficient)) : uint64_t(novelty_coefficient);
  const auto product_bound = negative_novelty ? uint64_t{1} << 63 : uint64_t(__INT64_MAX__);
  uint64_t magnitude{};
  if (!checked_mul(novel,coefficient_magnitude,magnitude) || magnitude > product_bound)
    return fail(err,errc::overflow,0,"weighted cost product/sum overflows int64");
  novelty = negative_novelty ? (magnitude == (uint64_t{1} << 63) ? (-__INT64_MAX__-1) : -int64_t(magnitude)) : int64_t(magnitude);
  if (__builtin_mul_overflow(difference,int64_t(parsimony_coefficient),&parsimony) ||
      __builtin_add_overflow(parsimony,novelty,&total))
    return fail(err,errc::overflow,0,"weighted cost product/sum overflows int64");
  delta = difference; combined = total; return true;
}

struct workspace::feedback_step {
  const graph& source;
  merge_dag& merger;
  memory_budget& controller;
  memory_budget (&working)[4];
  memory_budget (&assigned)[4];
  sampling_executor& executor;
  buffer<radius_spr_candidate>& candidates;
  buffer<radius_spr_report>& epochs;
  buffer<radius_spr_rank>& ranks;
  endpoint_step_observation* descent{};
  collect_step_observation* collect{};
  uint64_t reservation{};
  size_t rank{};
  radius_spr_collect_acceptance acceptance{radius_spr_collect_acceptance::strict_profitable};
  buffer<radius_spr_walk_step>* walk_steps{};
  resident_merger_walk_checkpoints_report* checkpoints{};
  resident_walk_fanout_report* fanout{};
  all_collect_observation* all{};
  const graph* const* fragment_sources{}; // Actual per-row frozen donors, never a synthetic source.
  resident_merger_fragments_all_report* fragment_report{};
  resident_merger_auto_all_report* automatic{};
  const bool* proper_sources{};
  resident_all_novelty_report* novelty{}; // Positive policy only; default has no query owners/work.
  memory_budget* novelty_memory{};
  merge_partition_view novelty_view{};
  resident_merger_auto_best_report* weighted{};
  bool shortlist{}; // CURRENT rounds only; direct assigned-TREE APIs stay exhaustive.
  bool baseline_last{}; // CURRENT rounds only; direct collectors retain baseline FIRST.
  parallel_scan_group* parallel{};
  evaluation_wave_group* evaluation{};
  fitch_verification_group* verification{};
  resident_merger_auto_radii_report* radii{};
  const bool* active_rows{};
  size_t radius_stage{};
  graph* refresh_trees{};
  const graph** selected_sources{};
  memory_budget* selected_memory{};
  memory_budget* refresh_memory{};
  minimum_sampling_policy sampling_policy{minimum_sampling_policy::local_edges};
  tree_sampling_domain sampling_domain{tree_sampling_domain::minimum_records};
  mutation_record_root_policy root_policy{mutation_record_root_policy::include_ua};
  bool emit_walk_baseline{true};
  bool evaluating{};
  bool ranking{};
  bool collecting() const noexcept { return all || collect || (fanout && ranking); }
  bool fragment_sink(size_t i) const noexcept { return fragment_sources && (!automatic || proper_sources[i]); }
  sampling_spr_batch_metrics& control_batch() noexcept {
    return automatic ? automatic->baseline_score_batch : fragment_report->baseline_score_batch;
  }
  working_fitch_metrics& control_score(size_t i) noexcept {
    return automatic ? automatic->baseline_score[i] : fragment_report->baseline_score[i];
  }
  sampling_job_status& control_status(size_t i) noexcept {
    return automatic ? automatic->baseline_score_status[i] : fragment_report->baseline_score_status[i];
  }
  uint64_t source_current(size_t count) const noexcept {
    if (!fragment_sources) return source.memory->current();
    uint64_t bytes{};
    for (size_t i = 0; i < count; ++i) {
      bool duplicate{};
      for (size_t j = 0; j < i; ++j) duplicate = duplicate || fragment_sources[j]->memory == fragment_sources[i]->memory;
      if (!duplicate) bytes += fragment_sources[i]->memory->current();
    }
    return bytes;
  }
  resident_collect_rank_report& rank_report() noexcept {
    if (weighted && evaluating) return weighted->evaluation_last;
    if (all) return all->last;
    return fanout && ranking ? fanout->rank[rank] : collect->rank[rank];
  }
  resident_feedback_assignment& assignment(bool baseline, size_t i) noexcept {
    if (all) return baseline ? all->baseline[i] : rank_report().jobs[i].assignment;
    if (!baseline && fanout && ranking) return fanout->rank[rank].jobs[i].assignment;
    if (checkpoints) return baseline ? checkpoints->baseline[i] : checkpoints->level[rank].jobs[i].checkpoint;
    if (collect) return baseline ? collect->baseline[i] : collect->rank[rank].jobs[i].assignment;
    return baseline ? descent->baseline[i] : descent->endpoint[i];
  }
  sampling_spr_batch_metrics& baseline_batch() noexcept {
    if (all) return all->baseline_batch;
    if (checkpoints) return checkpoints->baseline_batch;
    return collect ? collect->baseline_batch : descent->baseline_batch;
  }
  uint64_t& baseline_source_current() noexcept {
    if (all) return all->baseline_source_current_bytes;
    if (checkpoints) return checkpoints->baseline_source_current_bytes;
    return collect ? collect->baseline_source_current_bytes : descent->baseline_source_current_bytes;
  }
  uint64_t& baseline_controller_current() noexcept {
    if (all) return all->baseline_controller_current_bytes;
    if (checkpoints) return checkpoints->baseline_controller_current_bytes;
    return collect ? collect->baseline_controller_current_bytes : descent->baseline_controller_current_bytes;
  }
  void added(bool baseline, size_t i) noexcept {
    if (automatic) {
      if (baseline) { if (proper_sources[i]) ++automatic->fragment_baselines_added; else ++automatic->whole_baselines_added; }
      else { if (proper_sources[i]) ++automatic->fragment_alternatives_added; else ++automatic->whole_alternatives_added; }
    }
    if (all) {
      if (baseline) ++all->baseline_added;
      else { ++rank_report().added; ++all->alternatives_added; ++all->alternatives_added_per_row[i]; }
    } else if (!baseline && fanout && ranking) {
      ++fanout->rank[rank].added; ++fanout->alternatives_added;
    } else if (checkpoints) {
      if (baseline) ++checkpoints->baseline_added;
      else {
        ++checkpoints->level[rank].added; ++checkpoints->checkpoint_added;
        ++checkpoints->final[i].checkpoint_added;
      }
    } else if (collect) {
      if (baseline) ++collect->baseline_added;
      else { ++collect->rank[rank].added; ++collect->alternatives_added; }
    } else if (baseline) ++descent->baseline_added;
    else ++descent->endpoint_added;
  }
};

// Joined G and V phases reuse the same budget prefix; record arrays are distinct.
struct workspace::fitch_verification_group {
  worker_bank_provider storage;
  const workspace_options& options;
  resident_parallel_verification_report* report{};
  resident_parallel_generation_report* generated{};
  ogi::owned_object_array<memory_budget> budgets;
  ogi::owned_object_array<fitch_verify_lane> lanes;
  ogi::owned_object_array<fitch_generate_lane> generation_lanes;
  size_t count{}, verify_count{}, generate_count{};
  bool initialized{};
  fitch_verification_group(memory_budget& owner,const workspace_options& opts,
      resident_parallel_verification_report* observation,
      resident_parallel_generation_report* generation=nullptr) noexcept
      : storage{owner},options{opts},report{observation},generated{generation},
        verify_count{observation ? size_t(opts.fitch_verify_lanes) : 0},
        generate_count{generation ? size_t(opts.fitch_generate_lanes) : 0} {
    count=verify_count>generate_count ? verify_count : generate_count;
  }
  fitch_verification_group(const fitch_verification_group&)=delete;
  fitch_verification_group& operator=(const fitch_verification_group&)=delete;
  fitch_verification_group(fitch_verification_group&&)=delete;
  fitch_verification_group& operator=(fitch_verification_group&&)=delete;
  static void sum(uint64_t& target,uint64_t value) noexcept {
    if (!checked_add(target,value,target)) target=__UINT64_MAX__;
  }
  bool initialize(error& err) noexcept {
    if (!count || initialized) return true;
    if (!storage.prepare(budgets,count,err)) return false;
    while (budgets.size()<count)
      if(!storage.construct(budgets,err,options.score_bytes))return false;
    if (verify_count) {
      if (!storage.prepare(lanes,verify_count,err)) return false;
      for (size_t i=0;i<verify_count;++i) {
        if(!storage.construct(lanes,err))return false;
        lanes[i].memory=budgets.data()+i;
      }
    }
    if (generate_count) {
      if (!storage.prepare(generation_lanes,generate_count,err)) return false;
      for (size_t i=0;i<generate_count;++i) {
        if(!storage.construct(generation_lanes,err))return false;
        generation_lanes[i].memory=budgets.data()+i;
      }
    }
    initialized=true;
    return true;
  }
  void capture(const working_fitch_job& job,size_t row,uint64_t generation) noexcept {
    if (generated && job.parallel_generation.started) {
      ++generated->attempted;
      generated->completed+=job.parallel_generation.completed;
      sum(generated->total_ns,job.parallel_generation.total_ns);
      generated->last=job.parallel_generation;
      generated->last_row=row; generated->last_generation=generation;
    }
    if (!report || !job.parallel_verification.started) return;
    ++report->attempted;
    report->completed+=job.parallel_verification.completed;
    sum(report->total_ns,job.parallel_verification.total_ns);
    report->last=job.parallel_verification;
    report->last_row=row; report->last_generation=generation;
  }
  ~fitch_verification_group() {
    for (size_t i=0;i<budgets.size();++i) {
      auto& out=generated ? generated->scoring : report->scoring; const auto& owner=budgets[i];
      ++out.owners; sum(out.limit_bytes,owner.limit()); sum(out.current_bytes,owner.current());
      sum(out.peak_upper_bound_bytes,owner.peak()); sum(out.scratch_peak_upper_bound_bytes,owner.scratch_peak());
      sum(out.allocations,owner.allocation_count()); sum(out.tracked_copy_bytes,owner.tracked_copy_bytes());
    }
    // These are joined, nonowning records. End them before their budget
    // descriptors, preserving the original backing release order.
    generation_lanes.reset();lanes.reset();budgets.reset();
  }
};

struct workspace::run_owner {
  memory_budget controller;
  anchored_retained_session session;
  char name[64]{};
  object_handle source{};
  uint64_t waves{}, trials{}, reservation{};
  run_phase phase{run_phase::ready};
  errc problem{errc::none};
  uint64_t problem_offset{};
  explicit run_owner(uint64_t bytes) noexcept : controller{bytes} {}
};

workspace::workspace(memory_budget& memory, workspace_options options) noexcept : memory_{&memory}, options_{options} {}
workspace::~workspace() { clear(); }
void workspace::clear() noexcept {
  // Stop/join execution and retire every borrower before its graph/budget.
  clear_native_chart_session();
  clear_rs_local_domain();
  clear_rs_chart_session();
  clear_rs_chart_builder();
  clear_rs_descent_session();
  clear_rs_spr_session();
  clear_rs_local_spr_session();
  clear_rs_part_bank();
  clear_merger();
  if (run_) { run_->~run_owner(); memory_->deallocate(run_); run_ = nullptr; }
  if (run_generation_ != __UINT64_MAX__) ++run_generation_;
  for (auto& object : objects_) {
    if (object.value) { object.value->~graph(); memory_->deallocate(object.value); object.value = nullptr; }
    if (object.fold) { object.fold->~rs_fold(); memory_->deallocate(object.fold); object.fold = nullptr; }
    if (object.private_budget && object.kind != object_kind::rs_fold) {
      object.private_budget->~memory_budget(); memory_->deallocate(object.private_budget); object.private_budget = nullptr;
    }
    object.private_budget = nullptr;
    object.search_cursor = {};
    object.name[0] = 0; object.load_number = 0; object.kind = object_kind::loaded_dag;
    object.generation = detail::next_graph_generation(object.generation);
  }
  reclaim_rs_budgets();
}
uint64_t workspace::object_count() const noexcept {
  uint64_t count{}; for (const auto& object : objects_) if (object.occupied()) ++count; return count;
}
bool workspace::graph_slot(const char* name, uint32_t& slot, error& err,bool needs_slot) const noexcept {
  if (!valid_name(name)) return fail(err, errc::malformed, 0, "invalid object name (identifier, at most 63 bytes)");
  if(native_chart_name_is(name))
    return fail(err,errc::invalid_graph,0,"name is occupied by a native chart session");
  if (rs_local_domain_name() && !strcmp(rs_local_domain_name(),name)) return fail(err,errc::invalid_graph,0,"name is occupied by a local RS domain");
  if (run_ && !strcmp(run_->name, name)) return fail(err, errc::invalid_graph, 0, "name is occupied by a retained search");
  if (merger_name() && !strcmp(merger_name(), name)) return fail(err, errc::invalid_graph, 0, "name is occupied by a retained merger");
  if (rs_part_bank_name() && !strcmp(rs_part_bank_name(), name)) return fail(err, errc::invalid_graph, 0, "name is occupied by an RS part bank");
  if (rs_spr_session_name() && !strcmp(rs_spr_session_name(), name)) return fail(err, errc::invalid_graph, 0, "name is occupied by an RS SPR session");
  if (rs_local_spr_session_name() && !strcmp(rs_local_spr_session_name(), name)) return fail(err,errc::invalid_graph,0,"name is occupied by a local SPR session");
  if (rs_descent_session_name() && !strcmp(rs_descent_session_name(), name)) return fail(err,errc::invalid_graph,0,"name is occupied by an RS descent session");
  if (rs_chart_session_name() && !strcmp(rs_chart_session_name(), name)) return fail(err,errc::invalid_graph,0,"name is occupied by an RS chart session");
  if (rs_chart_builder_name() && !strcmp(rs_chart_builder_name(), name)) return fail(err,errc::invalid_graph,0,"name is occupied by an RS chart builder");
  slot = 16;
  for (uint32_t i = 0; i < 16; ++i) {
    if (objects_[i].occupied() && !strcmp(objects_[i].name, name))
      return fail(err, errc::invalid_graph, 0, "object name is occupied; replacement is not supported");
    if (!objects_[i].occupied() && detail::graph_generation_reusable(objects_[i].generation) && slot == 16) slot = i;
  }
  return !needs_slot || slot != 16 || fail(err, errc::resource_limit, 0, "workspace object limit (16) reached");
}
bool workspace::lookup(const char* name, object_handle& result, error& err) const noexcept {
  if (!valid_name(name)) return fail(err, errc::malformed, 0, "invalid object name (identifier, at most 63 bytes)");
  for (uint32_t i = 0; i < 16; ++i) if (objects_[i].occupied() && !strcmp(objects_[i].name, name)) {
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
  for (const auto* holder = rs_budgets_; holder; holder = holder->next)
    if (!add(result, holder->budget.limit())) return __UINT64_MAX__;
  if (run_ && !add(result, run_->reservation)) return __UINT64_MAX__;
  if (!add(result, merger_reserved_bytes())) return __UINT64_MAX__;
  if (!add(result, rs_part_bank_reserved_bytes())) return __UINT64_MAX__;
  if (!add(result, rs_spr_session_reserved_bytes())) return __UINT64_MAX__;
  if (!add(result, rs_descent_session_reserved_bytes())) return __UINT64_MAX__;
  if (!add(result, rs_chart_session_reserved_bytes())) return __UINT64_MAX__;
  if (!add(result, native_chart_session_reserved_bytes())) return __UINT64_MAX__;
  if (options_.grammar_union_trace && !add(result,options_.grammar_union_trace->reserved_bytes()))
    return __UINT64_MAX__;
  return result;
}
bool workspace::admission(uint64_t extra, bool replacing_run, error& err) const noexcept {
  auto planned = reserved_bytes();
  if (planned == __UINT64_MAX__) return fail(err, errc::overflow, 0, "workspace aggregate reservation overflow");
  if (replacing_run && run_) planned -= run_->reservation;
  if (!add(planned, extra)) return fail(err, errc::overflow, 0, "workspace aggregate reservation overflow");
  return planned <= options_.aggregate_bytes || fail(err, errc::resource_limit, 0, "workspace aggregate reserved limits exceed cap");
}
uint64_t workspace::owned_bytes() const noexcept {
  uint64_t result = memory_->current();
  for (const auto& object : objects_) if (object.value && object.private_budget && !add(result, object.private_budget->current())) return __UINT64_MAX__;
  for (const auto* holder = rs_budgets_; holder; holder = holder->next)
    if (!add(result, holder->budget.current())) return __UINT64_MAX__;
  if (run_) {
    const auto m = run_->session.metrics(); const auto* source = run_->session.source();
    // The session includes its borrowed source budget. It has already been
    // counted above, even when that budget also owns other workspace graphs.
    const auto source_current = source && source->memory ? source->memory->current() : 0;
    if (m.owned_live_bytes < source_current || !add(result, m.owned_live_bytes - source_current)) return __UINT64_MAX__;
  }
  if (!add(result, merger_owned_bytes())) return __UINT64_MAX__;
  if (!add(result, rs_part_bank_owned_bytes())) return __UINT64_MAX__;
  if (!add(result, rs_spr_session_owned_bytes())) return __UINT64_MAX__;
  if (!add(result, rs_descent_session_owned_bytes())) return __UINT64_MAX__;
  if (!add(result, rs_chart_session_owned_bytes())) return __UINT64_MAX__;
  if (!add(result, native_chart_session_owned_bytes())) return __UINT64_MAX__;
  return result;
}
uint64_t workspace::owned_peak_bytes() const noexcept {
  uint64_t result = memory_->peak();
  for (const auto& object : objects_) if (object.value && object.private_budget && !add(result, object.private_budget->peak())) return __UINT64_MAX__;
  for (const auto* holder = rs_budgets_; holder; holder = holder->next)
    if (!add(result, holder->budget.peak())) return __UINT64_MAX__;
  if (run_) {
    const auto metrics = run_->session.metrics(); const auto* source = run_->session.source();
    const auto source_peak = source && source->memory ? source->memory->peak() : 0;
    if (metrics.owned_peak_upper_bound_bytes < source_peak ||
        !add(result, metrics.owned_peak_upper_bound_bytes - source_peak)) return __UINT64_MAX__;
  }
  return add(result, merger_peak_bytes()) && add(result, rs_part_bank_peak_bytes()) &&
    add(result, rs_spr_session_peak_bytes()) && add(result,rs_descent_session_peak_bytes()) &&
    add(result,rs_chart_session_peak_bytes()) && add(result,native_chart_session_peak_bytes()) ? result : __UINT64_MAX__;
}
bool workspace::list_objects(workspace_snapshot& result, error& err) const noexcept {
  workspace_snapshot snapshot{};
  snapshot.main_owned_bytes = memory_->current(); snapshot.main_reserved_bytes = memory_->limit();
  snapshot.aggregate_limit_bytes = options_.aggregate_bytes;
  snapshot.load_count = loads_; snapshot.inspection_count = inspections_;
  for (uint32_t i = 0; i < 16; ++i) {
    const auto& object = objects_[i]; if (!object.occupied()) continue;
    auto& row = snapshot.graphs[snapshot.graph_count++];
    memcpy(row.name, object.name, strlen(object.name) + 1);
    row.handle = {i, object.generation, this}; row.kind = object.kind;
    if (object.value) {
      row.nodes = object.value->nodes.size(); row.edges = object.value->edges.size();
      row.mutations = object.value->mutations.size();
    } else {
      const auto& fold = object.fold->metrics();
      row.nodes = fold.nodes; row.edges = fold.alternatives;
      ++snapshot.fold_count;
    }
    row.load_number = object.load_number;
    row.private_budget = object.private_budget != nullptr;
    if (object.private_budget) {
      row.private_owned_bytes = object.private_budget->current(); row.private_reserved_bytes = object.private_budget->limit();
      if (object.value && (!add(snapshot.private_owned_bytes, row.private_owned_bytes) || !add(snapshot.private_reserved_bytes, row.private_reserved_bytes)))
        return fail(err, errc::overflow, 0, "workspace private inventory accounting overflow");
    }
  }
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
  if(native_chart_session_name()){
    resident_native_chart_session_report observed{};
    if(!describe_native_chart_session(observed,err))return false;
    snapshot.has_native_chart=true;auto& row=snapshot.native_chart;
    memcpy(row.name,native_chart_session_name(),strlen(native_chart_session_name())+1);
    row.handle=observed.session;row.source_slot=observed.operation.source_slot;
    row.source_generation=observed.operation.source_generation;row.chart=observed.operation.chart;
    row.controller=observed.operation.controller;row.scratch=observed.operation.scratch;
    row.finish_attempted=observed.finish_attempted;
    if(!add(snapshot.private_owned_bytes,native_chart_session_owned_bytes())||
       !add(snapshot.private_reserved_bytes,native_chart_session_reserved_bytes()))
      return fail(err,errc::overflow,0,"workspace native chart inventory accounting overflow");
  }
  if (rs_part_bank_name()) {
    rs_part_bank_stats bank{};
    if (!inspect_rs_part_bank({part_bank_generation_,this},bank,err)) return false;
    snapshot.has_part_bank=true;
    auto& row=snapshot.part_bank;
    memcpy(row.name,rs_part_bank_name(),strlen(rs_part_bank_name())+1);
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
    memcpy(row.name,rs_local_domain_name(),strlen(rs_local_domain_name())+1);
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
    memcpy(snapshot.run.name, run_->name, strlen(run_->name) + 1);
    snapshot.run.handle = {run_generation_, this}; snapshot.run.phase = run_->phase; snapshot.run.source = run_->source;
    snapshot.run_owned_bytes = metrics.owned_live_bytes - source_bytes; snapshot.run_reserved_bytes = run_->reservation;
  }
  if (merger_) {
    snapshot.has_merger = true;
    const auto* name = merger_name();
    memcpy(snapshot.merger.name, name, strlen(name) + 1);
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
bool workspace::validate_graphs(const object_handle* requested, size_t count,
                                resident_validation_report& report, error& err) const noexcept {
  object_handle handles[4]{};
  // A caller may reuse a source handle stored in the previous report. Capture
  // valid request storage before resetting that report, without dereferencing
  // null or out-of-range input spans on invalid calls.
  if (requested && count && count <= validation_batch_max_jobs)
    for (size_t i = 0; i < count; ++i) handles[i] = requested[i];
  report = {};
  resident_sample_timer elapsed{report.total_ns};
  report.count = count;
  if (!requested || !count || count > validation_batch_max_jobs)
    return fail(err, errc::resource_limit, 0, "resident validation needs 1..4 graph handles");

  const graph* sources[4]{};
  // Resolve the complete borrowed request before any allocation or validator
  // entry. Duplicate sources are independent read-only requests, not deduped.
  for (size_t i = 0; i < count; ++i) {
    report.jobs[i].source = handles[i];
  }
  for (size_t i = 0; i < count; ++i) {
    sources[i] = graph_view(handles[i], err);
    if (!sources[i]) { err.offset = i; return false; }
    if (!sources[i]->finalized || !sources[i]->memory || sources[i]->root >= sources[i]->nodes.size())
      return fail(err, errc::invalid_graph, i, "validation requires a finalized workspace graph with a valid root");
    if (sources[i]->nodes.size() > options_.max_nodes || sources[i]->edges.size() > options_.max_edges)
      return fail(err, errc::resource_limit, i, "validation source exceeds workspace graph bounds");
  }
  if (!options_.workers || options_.workers > 4 || !options_.controller_bytes || !options_.score_bytes)
    return fail(err, errc::resource_limit, 0, "invalid resident validation worker/controller/scratch plan");

  workspace_snapshot snapshot{};
  if (!list_objects(snapshot, err)) return false;
  uint64_t private_limits{}, reservation{};
  if (!checked_mul(count, options_.score_bytes, private_limits) ||
      !checked_add(snapshot.reserved_bytes, options_.controller_bytes, reservation) ||
      !checked_add(reservation, private_limits, reservation))
    return fail(err, errc::overflow, 0, "resident validation aggregate reservation overflow");
  report.reserved_bytes = reservation;
  if (reservation > options_.aggregate_bytes)
    return fail(err, errc::resource_limit, 0, "resident validation controller/scratch limits exceed aggregate capacity");

  // Stack descriptors acquire no main/private/run allocations. These fresh
  // budgets are mutually distinct, including for repeated source handles.
  memory_budget controller{options_.controller_bytes};
  memory_budget scratch[4]{memory_budget{options_.score_bytes}, memory_budget{options_.score_bytes},
                           memory_budget{options_.score_bytes}, memory_budget{options_.score_bytes}};
  validation_job jobs[4]{};
  report.controller.limit_bytes = options_.controller_bytes;
  for (size_t i = 0; i < count; ++i) {
    jobs[i].source = sources[i];
    jobs[i].options = {.memory=&scratch[i], .storage=options_.storage, .workers=1,
      .max_nodes=options_.max_nodes, .max_edges=options_.max_edges,
      .root_boundary={&sources[i]->genome_storage, sources[i]->nodes[sources[i]->root].genome}};
    report.jobs[i].scratch.limit_bytes = options_.score_bytes;
  }
  const validation_batch_options batch_options{.memory=&controller, .workers=options_.workers,
    .aggregate_owned_bytes=options_.aggregate_bytes, .cancellation=options_.cancellation};
  const bool succeeded = ogi_phylo::validation_batch(jobs, count, batch_options, report.batch, err);
  // Native scope, frames and pool have all joined/drained before these copied
  // observations. Never overwrite a completed result merely due to later stop.
  for (size_t i = 0; i < count; ++i) {
    auto& observed = report.jobs[i];
    const auto& job = jobs[i];
    observed.status = job.status;
    observed.problem = job.problem.code; observed.problem_offset = job.problem.offset;
    observed.validation = job.validation; observed.validation_ns = job.validation_ns;
    observed.scratch = validation_budget(scratch[i]);
  }
  report.controller = validation_budget(controller);
  return succeeded;
}
bool workspace::save_graph(object_handle handle, const char* path, memory_budget& writer,
                           error& err, native_save_metrics& metrics) const noexcept {
  metrics = {};
  const auto* value = graph_view(handle, err); if (!value) return false;
  if (objects_[handle.slot].kind == object_kind::anchored_fragment)
    return fail(err, errc::unsupported, 0, "anchored fragments cannot be saved by the native projection writer");
  if (!value->finalized) return fail(err, errc::invalid_graph, 0, "save requires a finalized workspace graph");
  if (!path || !*path || !strcmp(path, "-")) return fail(err, errc::malformed, 0, "save requires a nonempty file path, not stdout or REPL input");
  size_t length{}; while (length < 4096 && path[length]) ++length;
  if (length == 4096) return fail(err, errc::resource_limit, 0, "save path exceeds 4095 bytes");
  if (&writer == memory_ || (run_ && &writer == &run_->controller))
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
  // The existing writer acquires bounded private scratch before O_EXCL creation
  // and releases it on every path. No workspace owner or view is retired here.
  return save_native(*value, path, writer, err, metrics);
}
bool workspace::save_graph_newick(object_handle handle, const char* path, memory_budget& writer,
                                  error& err, newick_save_metrics& metrics) const noexcept {
  metrics = {};
  const auto* value = graph_view(handle, err); if (!value) return false;
  if (!value->finalized) return fail(err, errc::invalid_graph, 0, "save requires a finalized workspace graph");
  if (!path || !*path || !strcmp(path, "-")) return fail(err, errc::malformed, 0, "save requires a nonempty file path, not stdout or REPL input");
  size_t length{}; while (length < 4096 && path[length]) ++length;
  if (length == 4096) return fail(err, errc::resource_limit, 0, "save path exceeds 4095 bytes");
  if (&writer == memory_ || (run_ && &writer == &run_->controller))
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
  // Fixed-UA context is intentionally omitted by this topology projection.
  // No graph owner, source genome or run boundary is materialized or retired.
  return save_newick(*value, path, writer, err, metrics);
}
bool workspace::load(const char* name, const char* path, object_handle& result, error& err) noexcept {
  uint32_t slot{}; if (!graph_slot(name, slot, err) || !admission(0, false, err)) return false;
  if (!path || !*path || !strcmp(path, "-")) return fail(err, errc::malformed, 0, "load requires a nonempty file path (stdin belongs to the REPL)");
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
  memcpy(object.name, name, strlen(name) + 1); object.value = value; object.load_number = ++loads_;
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
  if (run_ && run_->source.owner == this && run_->source.slot == handle.slot && run_->source.generation == handle.generation)
    return fail(err, errc::invalid_graph, 0, "graph is a retained search source; retire that run before drop");
  auto& object = objects_[handle.slot];
  // Graph/table/genome destruction must run while its budget still exists.
  object.value->~graph(); memory_->deallocate(object.value); object.value = nullptr;
  if (object.private_budget) {
    object.private_budget->~memory_budget(); memory_->deallocate(object.private_budget); object.private_budget = nullptr;
  }
  object.name[0] = 0; object.load_number = 0; object.kind = object_kind::loaded_dag;
  object.generation = detail::next_graph_generation(object.generation);
  reclaim_rs_budgets();
  return true;
}
bool workspace::sample(const char* name, object_handle source_handle, uint64_t seed, uint64_t logical_id,
                       object_handle& result, error& err) noexcept {
  uint32_t slot{}; if (!graph_slot(name, slot, err) || !admission(0, false, err)) return false;
  const auto* source = graph_view(source_handle, err); if (!source) return false;
  if (objects_[source_handle.slot].kind == object_kind::anchored_fragment)
    return fail(err, errc::unsupported, 0, "anchored fragments cannot be sampled as complete graphs");
  load_options options{.memory=memory_, .storage=options_.storage, .workers=options_.workers,
                       .max_nodes=options_.max_nodes, .max_edges=options_.max_edges};
  tree_sampler sampler{};
  if (!sampler.initialize(*source, options, err)) return false;
  auto* allocation = memory_->allocate(sizeof(graph), err); if (!allocation) return false;
  auto* value = ::new (allocation) graph{}; sampling_metrics observed{};
  if (!sampler.sample(seed, logical_id, *value, options, observed, err) || !sampler.verify(*value, options, err)) {
    value->~graph(); memory_->deallocate(value); return false;
  }
  auto& object = objects_[slot]; memcpy(object.name, name, strlen(name) + 1);
  object.value = value; object.kind = object_kind::sampled_tree; object.load_number = 0;
  result = {slot, object.generation, this}; return true;
}
bool workspace::sample_trees(const char* prefix, object_handle source_handle, uint64_t seed,
                             uint64_t start, size_t count, object_handle (&outputs)[4],
                             resident_sample_report& report, error& err) noexcept {
  return sample_trees_impl(prefix, source_handle, seed, start, count, outputs, report, nullptr, err);
}
bool workspace::sample_min_trees(const char* prefix, object_handle source_handle, uint64_t seed,
                                 uint64_t start, size_t count, object_handle (&outputs)[4],
                                 resident_minimum_sample_report& report, error& err) noexcept {
  return sample_min_trees(prefix,source_handle,seed,start,count,minimum_sampling_policy::local_edges,outputs,report,err);
}
bool workspace::sample_min_trees(const char* prefix, object_handle source_handle, uint64_t seed,
                                 uint64_t start, size_t count, minimum_sampling_policy policy,
                                 object_handle (&outputs)[4], resident_minimum_sample_report& report,
                                 error& err) noexcept {
  if (policy != minimum_sampling_policy::local_edges && policy != minimum_sampling_policy::full_minimum_trees)
    return fail(err,errc::invalid_graph,0,"invalid minimum sampling policy");
  report = {}; report.preparation.policy = policy;
  return sample_trees_impl(prefix,source_handle,seed,start,count,outputs,report.common,&report,err,policy);
}
bool workspace::sample_max_trees(const char* prefix, object_handle source_handle, uint64_t seed,
                                 uint64_t start, size_t count, object_handle (&outputs)[4],
                                 resident_maximum_sample_report& report, error& err) noexcept {
  report = {};
  return sample_trees_impl(prefix,source_handle,seed,start,count,outputs,report.common,&report,err,
    minimum_sampling_policy::full_optimal_trees,mutation_record_objective::maximum);
}
bool workspace::sample_trees_impl(const char* prefix, object_handle source_handle, uint64_t seed,
                                  uint64_t start, size_t count, object_handle (&outputs)[4],
                                  resident_sample_report& report, resident_minimum_sample_report* minimum,
                                  error& err, minimum_sampling_policy policy, mutation_record_objective objective,
                                  resident_rf_sample_report* rf,object_handle reference_handle,rf_sampling_objective rf_objective) noexcept {
  report = {};
  resident_sample_timer elapsed{report.total_ns};
  report.source = source_handle; report.seed = seed; report.start = start; report.count = count;
  if (!count || count > 4)
    return fail(err, errc::resource_limit, 0, "resident sampling batch needs 1..4 outputs");
  if (!valid_name(prefix) || strlen(prefix) > 61)
    return fail(err, errc::malformed, 0, "invalid sampling prefix (identifier, at most 61 bytes)");
  char copied_prefix[62]{}; const auto prefix_size = strlen(prefix);
  memcpy(copied_prefix, prefix, prefix_size + 1);
  uint64_t last_id{};
  if (!checked_add(start, uint64_t(count - 1), last_id))
    return fail(err, errc::overflow, 0, "sampling logical ID range overflows");

  char names[4][64]{}; uint32_t slots[4]{}; bool reserved_slots[16]{};
  // The prefix itself is not a workspace owner. Copy all generated names and
  // preflight distinct reusable slots before acquiring any owner or scratch.
  for (size_t i = 0; i < count; ++i) {
    memcpy(names[i], copied_prefix, prefix_size);
    names[i][prefix_size] = '_'; names[i][prefix_size + 1] = char('0' + i);
    names[i][prefix_size + 2] = 0; report.jobs[i].id = start + i;
    uint32_t available{};
    if (!graph_slot(names[i], available, err)) { err.offset = i; return false; }
    slots[i] = 16;
    for (uint32_t j = 0; j < 16; ++j)
      if (!objects_[j].occupied() && !reserved_slots[j] && detail::graph_generation_reusable(objects_[j].generation)) {
        slots[i] = j; reserved_slots[j] = true; break;
      }
    if (slots[i] == 16)
      return fail(err, errc::resource_limit, i, "insufficient free workspace graph slots for sampling batch");
  }
  const auto* source = graph_view(source_handle, err); if (!source) return false;
  const graph* reference{};
  if (rf) {
    reference = graph_view(reference_handle,err); if (!reference) return false;
    if (objects_[reference_handle.slot].kind == object_kind::anchored_fragment)
      return fail(err,errc::unsupported,0,"anchored fragments cannot be complete-graph RF references");
  }
  if (objects_[source_handle.slot].kind == object_kind::anchored_fragment)
    return fail(err, errc::unsupported, 0, "anchored fragments cannot enter a complete-graph sampling batch");
  if (!source->finalized || source->root >= source->nodes.size() ||
      source->nodes.size() > options_.max_nodes || source->edges.size() > options_.max_edges)
    return fail(err, errc::resource_limit, 0, "sampling source exceeds workspace graph bounds");
  if (!options_.workers || options_.workers > 64 || !options_.controller_bytes || !options_.output_bytes)
    return fail(err, errc::resource_limit, 0, "invalid resident sampling worker/controller/output plan");
  workspace_snapshot snapshot{}; if (!list_objects(snapshot, err)) return false;
  uint64_t private_limits{}, reservation{};
  if (!checked_mul(count, options_.output_bytes, private_limits) ||
      !checked_add(snapshot.reserved_bytes, options_.controller_bytes, reservation) ||
      !checked_add(reservation, private_limits, reservation))
    return fail(err, errc::overflow, 0, "resident sampling aggregate reservation overflow");
  report.reserved_bytes = reservation;
  if (reservation > options_.aggregate_bytes)
    return fail(err, errc::resource_limit, 0, "resident sampling controller/output limits exceed aggregate capacity");
  report.controller.limit_bytes = options_.controller_bytes;
  for (size_t i = 0; i < count; ++i) report.jobs[i].output.limit_bytes = options_.output_bytes;
  auto cancelled = [&]() noexcept {
    if (!options_.cancellation.stop_requested()) return false;
    report.cancelled = true;
    fail(err, errc::unsupported, 0, "resident sampling cancelled at a synchronous boundary; no outputs published");
    return true;
  };
  if (cancelled()) return false;

  memory_budget controller{options_.controller_bytes};
  memory_budget* private_memory[4]{}; graph* values[4]{}; sampling_job jobs[4]{};
  const bool succeeded = [&]() noexcept {
    // Minimum samplers also borrow this controller-owned immutable cost plan.
    // It survives every query/verification and retires before the controller
    // observation below. Uniform mode leaves this owner entirely unallocated.
    minimum_mutation_plan minimum_plan{};
    rf_sampling_plan rf_plan{};
    tree_sampler sampler{};
    // The sampler retains its frozen source, not initialization options.
    // The ACTUAL boundary must therefore be explicit here AND in each job.
    load_options prepare_options{.memory=&controller, .storage=options_.storage, .workers=1,
      .max_nodes=options_.max_nodes, .max_edges=options_.max_edges,
      .root_boundary={&source->genome_storage, source->nodes[source->root].genome}};
    const auto prepare_start = clock_ns();
    if (rf) {
      report.source_prepared = rf_plan.initialize(*source,*reference,prepare_options,rf_objective,
        minimum_sampling_policy::full_optimal_trees,rf->preparation,err,options_.cancellation) && sampler.initialize(rf_plan,err);
      if (rf->preparation.cancelled) report.cancelled = true;
    } else if (minimum) {
      report.source_prepared = minimum_plan.initialize(*source, prepare_options, objective,
        mutation_record_root_policy::include_ua,policy,policy == minimum_sampling_policy::full_optimal_trees
          ? tree_count_scope::optimal : tree_count_scope::none,
        minimum->preparation, err, options_.cancellation) && sampler.initialize(minimum_plan, err);
      if (minimum->preparation.cancelled) report.cancelled = true;
    } else report.source_prepared = sampler.initialize(*source, prepare_options, err);
    report.source_prepare_ns = clock_ns() - prepare_start;
    if (!report.source_prepared || cancelled()) return false;
    // Initialization scratch is gone. One reused controller now acquires the
    // runtime, while each output receives a distinct persistent private LIMIT.
    for (size_t i = 0; i < count; ++i) {
      auto* budget_allocation = memory_->allocate(sizeof(memory_budget), err);
      if (!budget_allocation) return false;
      private_memory[i] = ::new (budget_allocation) memory_budget{options_.output_bytes};
      auto* graph_allocation = memory_->allocate(sizeof(graph), err);
      if (!graph_allocation) return false;
      values[i] = ::new (graph_allocation) graph{};
      jobs[i].id = start + i; jobs[i].output = values[i];
      jobs[i].options = {.memory=private_memory[i], .storage=options_.storage, .workers=1,
        .max_nodes=options_.max_nodes, .max_edges=options_.max_edges,
        .root_boundary={&source->genome_storage, source->nodes[source->root].genome}};
    }
    if (cancelled()) return false;
    sampling_batch_options batch_options{.memory=&controller, .workers=options_.workers,
      .aggregate_owned_bytes=options_.aggregate_bytes, .cancellation=options_.cancellation};
    if (minimum) {
      minimum->native_source_current_bytes = source->memory->current();
      minimum->native_controller_current_bytes = controller.current();
    }
    if (rf) {
      rf->native_source_current_bytes = source->memory->current();
      rf->native_controller_current_bytes = controller.current();
    }
    const bool completed = ogi_phylo::sample_batch(sampler, seed, jobs, count, batch_options, report.batch, err);
    for (size_t i = 0; i < count; ++i) {
      auto& observed = report.jobs[i]; const auto& job = jobs[i];
      observed.status = job.status; observed.problem = job.problem.code; observed.problem_offset = job.problem.offset;
      observed.sampling = job.sampling; observed.validation = job.validation;
    }
    report.cancelled = report.batch.cancelled != 0;
    if (!completed || cancelled()) return false;

    // The native batch and every deferred frame have drained. Publish all
    // verified owners in one bounded noninterruptible commit, with slot ABA
    // generations untouched. No request/input pointer is stored in an owner.
    object_handle committed[4]{};
    for (size_t i = 0; i < count; ++i) {
      auto& object = objects_[slots[i]];
      memcpy(object.name, names[i], strlen(names[i]) + 1);
      object.value = values[i]; object.private_budget = private_memory[i];
      object.kind = object_kind::sampled_tree; object.load_number = 0;
      report.jobs[i].output = sample_budget(*private_memory[i]);
      values[i] = nullptr; private_memory[i] = nullptr;
      committed[i] = {slots[i], object.generation, this};
    }
    report.published = count;
    for (size_t i = 0; i < count; ++i) outputs[i] = committed[i];
    return true;
  }();
  // Even native successful siblings are unpublished on failure. Destroy each
  // graph while its own budget is still alive, then observe actual current0.
  for (size_t i = 0; i < count; ++i) {
    if (values[i]) { values[i]->~graph(); memory_->deallocate(values[i]); }
    if (private_memory[i]) {
      report.jobs[i].output = sample_budget(*private_memory[i]);
      private_memory[i]->~memory_budget(); memory_->deallocate(private_memory[i]);
    }
  }
  report.controller = sample_budget(controller);
  return succeeded;
}
bool workspace::sample_rf_trees(const char* prefix,object_handle source,object_handle reference,
    uint64_t seed,uint64_t start,size_t count,rf_sampling_objective objective,
    object_handle (&outputs)[4],resident_rf_sample_report& report,error& err) noexcept {
  if(objective!=rf_sampling_objective::minimum_sum && objective!=rf_sampling_objective::maximum_sum)
    return fail(err,errc::invalid_graph,0,"invalid RF sampling objective");
  report={};report.reference=reference;
  return sample_trees_impl(prefix,source,seed,start,count,outputs,report.common,nullptr,err,
    minimum_sampling_policy::full_optimal_trees,mutation_record_objective::minimum,&report,reference,objective);
}
bool workspace::trim_max_graph(const char* name, object_handle source_handle, object_handle& output,
                               resident_record_trim_report& report, error& err) noexcept {
  report = {}; report.source = source_handle;
  resident_sample_timer elapsed{report.total_ns};
  uint32_t slot{}; if (!graph_slot(name,slot,err)) return false;
  const auto* source = graph_view(source_handle,err); if (!source) return false;
  if (objects_[source_handle.slot].kind == object_kind::anchored_fragment)
    return fail(err,errc::unsupported,0,"anchored fragments cannot enter complete-graph maximum trimming");
  if (!source->finalized || source->root >= source->nodes.size() ||
      source->nodes.size() > options_.max_nodes || source->edges.size() > options_.max_edges)
    return fail(err,errc::resource_limit,0,"maximum trimming source exceeds workspace graph bounds");
  if (!options_.controller_bytes || !options_.score_bytes || !options_.output_bytes)
    return fail(err,errc::resource_limit,0,"maximum trimming needs positive controller/score/output limits");
  workspace_snapshot inventory{}; if (!list_objects(inventory,err)) return false;
  if (!checked_add(inventory.reserved_bytes,options_.controller_bytes,report.reserved_bytes) ||
      !checked_add(report.reserved_bytes,options_.score_bytes,report.reserved_bytes) ||
      !checked_add(report.reserved_bytes,options_.output_bytes,report.reserved_bytes))
    return fail(err,errc::overflow,0,"maximum trimming aggregate reservation overflows");
  if (report.reserved_bytes > options_.aggregate_bytes)
    return fail(err,errc::resource_limit,0,"maximum trimming limits exceed aggregate capacity");
  memory_budget controller{options_.controller_bytes}, score{options_.score_bytes};
  memory_budget* owned{}; graph* value{};
  report.attempted = true;
  const bool succeeded = [&]() noexcept {
    mutation_record_plan plan{};
    const load_options prepare{.memory=&controller,.storage=options_.storage,.workers=1,
      .max_nodes=options_.max_nodes,.max_edges=options_.max_edges,
      .root_boundary={&source->genome_storage,source->nodes[source->root].genome}};
    if (!plan.initialize(*source,prepare,mutation_record_objective::maximum,
        mutation_record_root_policy::include_ua,minimum_sampling_policy::local_edges,tree_count_scope::none,
        report.preparation,err,options_.cancellation)) return false;
    auto* budget_allocation = memory_->allocate(sizeof(memory_budget),err); if (!budget_allocation) return false;
    owned = ::new (budget_allocation) memory_budget{options_.output_bytes};
    auto* graph_allocation = memory_->allocate(sizeof(graph),err); if (!graph_allocation) return false;
    value = ::new (graph_allocation) graph{};
    auto options = prepare; options.memory = owned;
    if (!plan.trim(*value,options,report.trim,err,options_.cancellation)) return false;
    options.memory = &score;
    if (!plan.verify_trim(*value,options,report.verification,err,options_.cancellation)) return false;
    report.completed = true;
    auto& object = objects_[slot]; memcpy(object.name,name,strlen(name)+1);
    object.value = value; object.private_budget = owned; object.kind = object_kind::merged_result; object.load_number = 0;
    report.output = sample_budget(*owned); value = nullptr; owned = nullptr;
    output = {slot,object.generation,this}; report.published = true;
    return true;
  }();
  if (value) { value->~graph(); memory_->deallocate(value); }
  if (owned) {
    report.output = sample_budget(*owned); owned->~memory_budget(); memory_->deallocate(owned);
  }
  report.cancelled = report.preparation.cancelled || report.trim.cancelled || report.verification.cancelled;
  report.controller = sample_budget(controller); report.score = sample_budget(score);
  return succeeded;
}
bool workspace::trim_rf_graph(const char* name,object_handle source_handle,object_handle reference_handle,
    rf_sampling_objective objective,object_handle& output,resident_rf_trim_report& report,error& err) noexcept {
  if(objective!=rf_sampling_objective::minimum_sum && objective!=rf_sampling_objective::maximum_sum)
    return fail(err,errc::invalid_graph,0,"invalid RF trim objective");
  report={};report.source=source_handle;report.reference=reference_handle;
  resident_sample_timer elapsed{report.total_ns};
  uint32_t slot{};if(!graph_slot(name,slot,err))return false;
  const auto* source=graph_view(source_handle,err);if(!source)return false;
  const auto* reference=graph_view(reference_handle,err);if(!reference)return false;
  if(objects_[source_handle.slot].kind==object_kind::anchored_fragment || objects_[reference_handle.slot].kind==object_kind::anchored_fragment)
    return fail(err,errc::unsupported,0,"anchored fragments cannot enter complete-graph RF trimming");
  if(!source->finalized || source->root>=source->nodes.size() || source->nodes.size()>options_.max_nodes || source->edges.size()>options_.max_edges)
    return fail(err,errc::resource_limit,0,"RF trimming source exceeds workspace graph bounds");
  if(!options_.controller_bytes || !options_.score_bytes || !options_.output_bytes)
    return fail(err,errc::resource_limit,0,"RF trimming needs positive controller/score/output limits");
  workspace_snapshot inventory{};if(!list_objects(inventory,err))return false;
  if(!checked_add(inventory.reserved_bytes,options_.controller_bytes,report.reserved_bytes) ||
     !checked_add(report.reserved_bytes,options_.score_bytes,report.reserved_bytes) ||
     !checked_add(report.reserved_bytes,options_.output_bytes,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RF trimming aggregate reservation overflows");
  if(report.reserved_bytes>options_.aggregate_bytes)return fail(err,errc::resource_limit,0,"RF trimming limits exceed aggregate capacity");
  memory_budget controller{options_.controller_bytes},score{options_.score_bytes};memory_budget* owned{};graph* value{};
  report.attempted=true;
  const bool succeeded=[&]() noexcept {
    rf_sampling_plan plan{};
    const load_options prepare{.memory=&controller,.storage=options_.storage,.workers=1,
      .max_nodes=options_.max_nodes,.max_edges=options_.max_edges,
      .root_boundary={&source->genome_storage,source->nodes[source->root].genome}};
    if(!plan.initialize(*source,*reference,prepare,objective,report.preparation,err,options_.cancellation))return false;
    auto* allocation=memory_->allocate(sizeof(memory_budget),err);if(!allocation)return false;
    owned=::new(allocation)memory_budget{options_.output_bytes};
    allocation=memory_->allocate(sizeof(graph),err);if(!allocation)return false;value=::new(allocation)graph{};
    auto options=prepare;options.memory=owned;if(!plan.trim(*value,options,report.trim,err,options_.cancellation))return false;
    options.memory=&score;if(!plan.verify_trim(*value,options,report.verification,err,options_.cancellation))return false;
    report.completed=true;auto& object=objects_[slot];memcpy(object.name,name,strlen(name)+1);
    object.value=value;object.private_budget=owned;object.kind=object_kind::merged_result;object.load_number=0;
    report.output=sample_budget(*owned);value=nullptr;owned=nullptr;output={slot,object.generation,this};report.published=true;return true;
  }();
  if(value){value->~graph();memory_->deallocate(value);}if(owned){report.output=sample_budget(*owned);owned->~memory_budget();memory_->deallocate(owned);}
  report.cancelled=report.preparation.cancelled || report.trim.cancelled || report.verification.cancelled;
  report.controller=sample_budget(controller);report.score=sample_budget(score);return succeeded;
}
bool workspace::spr_trees(const char* prefix, const object_handle* requested, size_t count,
                         uint64_t seed, uint64_t start, uint64_t trials,
                         object_handle (&outputs)[4], resident_spr_report& report, error& err) noexcept {
  report = {};
  report.seed = seed; report.start = start; report.trials = trials; report.count = count;
  return spr_trees_impl(prefix, requested, count, seed, start, trials, outputs, &report, nullptr, nullptr, nullptr, err);
}
bool workspace::spr_min_trees(const char* prefix, object_handle source, uint64_t sample_seed,
                             uint64_t spr_seed, uint64_t start, size_t count, uint64_t trials,
                             object_handle (&outputs)[4], resident_minimum_spr_report& report,
                             error& err) noexcept {
  report = {}; report.sample_seed = sample_seed;
  report.common.seed = spr_seed; report.common.start = start;
  report.common.trials = trials; report.common.count = count;
  const object_handle sources[4]{source, source, source, source};
  return spr_trees_impl(prefix, sources, count, spr_seed, start, trials, outputs, &report.common, &report, nullptr, nullptr, err);
}
bool workspace::spr_min_best_trees(const char* prefix, object_handle source, uint64_t sample_seed,
                                  uint64_t start, size_t count, uint64_t radius, uint64_t pair_cap,
                                  object_handle (&outputs)[4], resident_minimum_best_spr_report& report,
                                  error& err) noexcept {
  report = {}; report.sample_seed = sample_seed; report.start = start; report.count = count;
  report.radius = radius; report.pair_cap = pair_cap;
  const object_handle sources[4]{source, source, source, source};
  return spr_trees_impl(prefix, sources, count, 0, start, 0, outputs, nullptr, nullptr, &report, nullptr, err);
}
bool workspace::spr_min_descent_trees(const char* prefix, object_handle source, uint64_t sample_seed,
                                     uint64_t start, size_t count, uint64_t radius, uint64_t pair_cap,
                                     uint64_t max_epochs, object_handle (&outputs)[4],
                                     resident_minimum_descent_spr_report& report, error& err) noexcept {
  report = {}; report.sample_seed = sample_seed; report.start = start; report.count = count;
  report.radius = radius; report.pair_cap = pair_cap; report.max_epochs = max_epochs;
  const object_handle sources[4]{source, source, source, source};
  return spr_trees_impl(prefix, sources, count, 0, start, 0, outputs, nullptr, nullptr, nullptr, &report, err);
}
bool workspace::spr_min_feedback(const char* destination, object_handle base_handle, uint64_t sample_seed,
                                 size_t count, uint64_t radius, uint64_t pair_cap,
                                 uint64_t max_epochs, uint64_t rounds, object_handle& result,
                                 resident_minimum_feedback_report& report, error& err) noexcept {
  const auto previous_result = result;
  report = {}; result = previous_result;
  report.source = base_handle; report.sample_seed = sample_seed; report.count = count;
  report.radius = radius; report.pair_cap = pair_cap; report.max_epochs = max_epochs; report.rounds = rounds;
  return spr_feedback_impl(destination, base_handle, sample_seed, count, radius, pair_cap, max_epochs,
    rounds, result, &report, nullptr, err);
}
bool workspace::spr_min_collect(const char* destination, object_handle base_handle, uint64_t sample_seed,
                                size_t count, uint64_t radius, uint64_t pair_cap,
                                uint64_t max_moves, uint64_t rounds, object_handle& result,
                                resident_minimum_collect_report& report, error& err) noexcept {
  const auto previous_result = result;
  report = {}; result = previous_result;
  report.source = base_handle; report.sample_seed = sample_seed; report.count = count;
  report.radius = radius; report.pair_cap = pair_cap; report.max_moves = max_moves; report.rounds = rounds;
  return spr_feedback_impl(destination, base_handle, sample_seed, count, radius, pair_cap, max_moves,
    rounds, result, nullptr, &report, err);
}
bool workspace::spr_feedback_impl(const char* destination, object_handle base_handle, uint64_t sample_seed,
                                  size_t count, uint64_t radius, uint64_t pair_cap,
                                  uint64_t search_bound, uint64_t rounds, object_handle& result,
                                  resident_minimum_feedback_report* feedback,
                                  resident_minimum_collect_report* collect, error& err) noexcept {
  auto report = collect ? feedback_observation{*collect} : feedback_observation{*feedback};
  resident_sample_timer elapsed{report.total_ns};
  bool succeeded{};
  struct outcome {
    feedback_observation& report; error& error_value; bool& succeeded;
    ~outcome() { if (!succeeded) { report.problem = error_value.code; report.problem_offset = error_value.offset; } }
  } observed_outcome{report, err, succeeded};
  if (!valid_name(destination)) return fail(err, errc::malformed, 0, "invalid feedback destination (identifier, at most 63 bytes)");
  char name[64]{}; memcpy(name, destination, strlen(destination) + 1);
  uint32_t slot{}; if (!graph_slot(name, slot, err)) return false;
  if (!count || count > 4 || !rounds || rounds > 2 || !radius || !pair_cap || !search_bound ||
      (collect && search_bound > 4))
    return fail(err, errc::resource_limit, 0, collect
      ? "collection needs count1..4, rounds1..2, max moves1..4 and positive radius/pair cap"
      : "feedback needs count1..4, rounds1..2 and positive radius/pair cap/epochs");
  if (!valid_genome_access(options_.genome_access) || !valid_emission(options_.emission))
    return fail(err, errc::invalid_graph, 0, "invalid feedback Fitch policy");
  if (!valid_radius_scoring(options_.radius_scoring))
    return fail(err,errc::invalid_graph,0,"invalid workspace radius scoring policy");
  const bool indexed = collect && options_.radius_scoring == working_fitch_scoring::affected_ancestors;
  if (indexed && !options_.score_bytes)
    return fail(err,errc::resource_limit,0,"cached radius scans need a positive SCORE limit");
  if (!options_.workers || options_.workers > 64 || !options_.controller_bytes || !options_.merge_bytes ||
      !options_.working_bytes || !options_.output_bytes || !options_.max_nodes || !options_.max_edges ||
      !options_.max_search_nodes || !options_.max_search_leaves || !options_.tile_sites)
    return fail(err, errc::resource_limit, 0, "invalid feedback worker/graph/private budget plan");
  uint64_t slots{}, edges{}, records{}, candidate_bytes{}, result_bytes{}, journal_bytes{}, ids{};
  const uint64_t result_size = collect ? sizeof(radius_spr_rank) : sizeof(radius_spr_report);
  if (!checked_add(pair_cap, collect ? search_bound : 1, slots) ||
      (!collect && !checked_mul(slots, search_bound, slots)) ||
      !checked_mul(slots, 4, edges) || slots > uint64_t(__INT64_MAX__) || edges > uint64_t(__INT64_MAX__) ||
      slots > __SIZE_MAX__ / (2 * sizeof(uint64_t)) ||
      !checked_mul(count, pair_cap, records) || records > __SIZE_MAX__ / sizeof(radius_spr_candidate) ||
      !checked_mul(records, sizeof(radius_spr_candidate), candidate_bytes) ||
      !checked_mul(count, search_bound, records) || records > __SIZE_MAX__ / result_size ||
      !checked_mul(records, result_size, result_bytes) ||
      !checked_add(candidate_bytes, result_bytes, journal_bytes) || journal_bytes > __SIZE_MAX__ ||
      !checked_mul(rounds, count, ids))
    return fail(err, errc::overflow, 0, "feedback stable history/journal/logical ID plan overflows");
  const auto* base = graph_view(base_handle, err); if (!base) return false;
  if (objects_[base_handle.slot].kind == object_kind::anchored_fragment || !base->finalized ||
      !base->memory || base->root >= base->nodes.size())
    return fail(err, errc::invalid_graph, 0, "feedback requires an ordinary finalized complete BASE");
  if (base->nodes.size() > options_.max_nodes || base->edges.size() > options_.max_edges)
    return fail(err, errc::resource_limit, 0, "feedback BASE exceeds global graph bounds");
  const auto boundary = base->nodes[base->root].genome;
  if (boundary.id || boundary.count) {
    genome_difference_cursor probe{}; error ignored{};
    if (base->genome_storage.begin_difference(boundary, boundary, probe, ignored))
      return fail(err, errc::unsupported, base->root, "feedback requires an ordinary reference-UA BASE");
  }
  workspace_snapshot inventory{}; if (!list_objects(inventory, err)) return false;
  uint64_t per_job{}, private_limits{}, reservation{};
  if (!checked_add(options_.working_bytes, options_.output_bytes, per_job) ||
      (indexed && !checked_add(per_job,options_.score_bytes,per_job)) ||
      !checked_mul(count, per_job, private_limits) ||
      !checked_add(inventory.reserved_bytes, options_.merge_bytes, reservation) ||
      !checked_add(reservation, options_.output_bytes, reservation) ||
      !checked_add(reservation, options_.controller_bytes, reservation) ||
      !checked_add(reservation, private_limits, reservation))
    return fail(err, errc::overflow, 0, "feedback aggregate reservation overflows");
  report.reserved_bytes = reservation;
  if (reservation > options_.aggregate_bytes)
    return fail(err, errc::resource_limit, 0, "feedback held/private LIMITs exceed aggregate capacity");
  const auto cancelled = [&]() noexcept {
    if (!options_.cancellation.stop_requested()) return false;
    report.cancelled = true;
    fail(err, errc::unsupported, 0, "feedback cancelled at a synchronous boundary; no result published");
    return true;
  };
  if (cancelled()) return false;

  memory_budget controller{options_.controller_bytes}, merge_memory{options_.merge_bytes};
  memory_budget working_memory[4]{memory_budget{options_.working_bytes}, memory_budget{options_.working_bytes},
                                 memory_budget{options_.working_bytes}, memory_budget{options_.working_bytes}};
  memory_budget assigned_memory[4]{memory_budget{options_.output_bytes}, memory_budget{options_.output_bytes},
                                  memory_budget{options_.output_bytes}, memory_budget{options_.output_bytes}};
  memory_budget* generation_memory{}; graph* generation{};
  {
    merge_dag merger{};
    sampling_executor executor{};
    buffer<radius_spr_candidate> candidates{controller, true};
    buffer<radius_spr_report> epochs{controller, true};
    buffer<radius_spr_rank> ranks{controller, true};
    succeeded = [&]() noexcept {
      const load_options merge_options{.memory=&merge_memory, .storage=options_.storage, .workers=1,
        .max_nodes=options_.max_nodes, .max_edges=options_.max_edges};
      auto started = clock_ns(); report.initialized = merger.initialize(merge_options, err);
      report.initialize_ns = clock_ns() - started;
      if (!report.initialized || cancelled()) return false;
      report.base_attempted = true; started = clock_ns(); report.base_added = merger.add(*base, err);
      report.base_add_ns = clock_ns() - started;
      if (!report.base_added || cancelled()) return false;
      auto* allocation = memory_->allocate(sizeof(memory_budget), err); if (!allocation) return false;
      generation_memory = ::new (allocation) memory_budget{options_.output_bytes};
      const auto snapshot = [&](resident_feedback_snapshot& observed) noexcept {
        if (cancelled()) return false;
        // The previous step returned only after all source-borrowing records,
        // projections and working owners retired; reuse ONE generation owner.
        if (generation) { generation->~graph(); memory_->deallocate(generation); generation = nullptr; }
        auto* value = memory_->allocate(sizeof(graph), err); if (!value) return false;
        generation = ::new (value) graph{};
        const load_options options{.memory=generation_memory, .storage=options_.storage, .workers=1,
          .max_nodes=options_.max_nodes, .max_edges=options_.max_edges};
        observed.attempted = true; auto phase_start = clock_ns();
        observed.complete = merger.snapshot_prepared(*generation, options, observed.plan, err);
        observed.snapshot_ns = clock_ns() - phase_start;
        if (!observed.complete) return false;
        observed.nodes = generation->nodes.size(); observed.edges = generation->edges.size();
        observed.mutations = generation->mutations.size(); observed.alleles = generation->alleles.size();
        if (cancelled()) return false;
        phase_start = clock_ns(); observed.validated = validate_semantics(*generation, options, err, &observed.validation);
        observed.validation_ns = clock_ns() - phase_start;
        return observed.validated && !cancelled();
      };
      // Even round0 samples the canonical accumulator, not raw record counts.
      if (!snapshot(report.initial)) return false;
      const sampling_batch_options batch_options{.memory=&controller, .workers=options_.workers,
        .aggregate_owned_bytes=options_.aggregate_bytes, .cancellation=options_.cancellation};
      if (!executor.initialize(count, batch_options, err) || cancelled()) return false;
      for (uint64_t round = 0; round < rounds; ++round) {
        if (cancelled()) return false;
        ++report.attempted_rounds;
        if (collect) {
          auto& observed = collect->round[round];
          observed.attempted = true; observed.round = round; observed.generation = round;
          resident_sample_timer round_elapsed{observed.total_ns};
          auto& phase = observed.phase;
          phase.sample_seed = sample_seed; phase.start = round * count; phase.count = count;
          phase.radius = radius; phase.pair_cap = pair_cap; phase.max_moves = search_bound;
          bool completed{};
          {
            collect_step_observation collection{observed};
            feedback_step step{*generation, merger, controller, working_memory, assigned_memory,
                               executor, candidates, epochs, ranks, nullptr, &collection, reservation};
            object_handle unused[4]{};
            completed = spr_trees_impl(nullptr, nullptr, count, 0, phase.start, 0, unused,
              nullptr, nullptr, nullptr, nullptr, err, &step, &phase);
          }
          report.cancelled = report.cancelled || phase.cancelled;
          if (!completed || !snapshot(observed.snapshot)) return false;
          observed.completed = true;
        } else {
          auto& observed = feedback->round[round];
          observed.attempted = true; observed.round = round; observed.generation = round;
          resident_sample_timer round_elapsed{observed.total_ns};
          auto& phase = observed.phase;
          phase.sample_seed = sample_seed; phase.start = round * count; phase.count = count;
          phase.radius = radius; phase.pair_cap = pair_cap; phase.max_epochs = search_bound;
          bool completed{};
          {
            endpoint_step_observation endpoint{observed};
            feedback_step step{*generation, merger, controller, working_memory, assigned_memory,
                               executor, candidates, epochs, ranks, &endpoint, nullptr, reservation};
            object_handle unused[4]{};
            completed = spr_trees_impl(nullptr, nullptr, count, 0, phase.start, 0, unused,
              nullptr, nullptr, nullptr, &phase, err, &step);
          }
          report.cancelled = report.cancelled || phase.cancelled;
          if (!completed || !snapshot(observed.snapshot)) return false;
          observed.completed = true;
        }
        ++report.completed_rounds;
      }
      if (cancelled()) return false;
      auto& object = objects_[slot];
      memcpy(object.name, name, strlen(name) + 1); object.value = generation; object.private_budget = generation_memory;
      object.kind = object_kind::merged_result; object.load_number = 0;
      result = {slot, object.generation, this}; report.result = result; report.published = true;
      report.output = spr_budget(*generation_memory); generation = nullptr; generation_memory = nullptr;
      return true;
    }();
    report.merge = merger.metrics;
  }
  // Native accumulator/runtime/journals are gone before their budget snapshots.
  if (generation) { generation->~graph(); memory_->deallocate(generation); }
  if (generation_memory) {
    report.output = spr_budget(*generation_memory);
    generation_memory->~memory_budget(); memory_->deallocate(generation_memory);
  }
  report.controller = spr_budget(controller); report.merger = spr_budget(merge_memory);
  for (size_t i = 0; i < count; ++i) {
    report.working[i] = spr_budget(working_memory[i]); report.assigned[i] = spr_budget(assigned_memory[i]);
  }
  return succeeded;
}
bool workspace::produce_merger_trees_impl(merge_dag& merger, uint64_t sample_seed, uint64_t move_seed,
                                          uint64_t start, size_t count, uint64_t radius, uint64_t pair_cap,
                                          uint64_t bound, radius_spr_collect_acceptance acceptance,
                                          resident_merger_collect_report* collect,
                                          resident_merger_walk_report* walk, error& err,
                                          resident_merger_walk_checkpoints_report* checkpoints,
                                          resident_walk_fanout_report* fanout,
                                          resident_merger_collect_all_report* all,
                                          minimum_sampling_policy sampling_policy,
                                          mutation_record_root_policy root_policy,
                                          bool emit_walk_baseline) noexcept {
  const bool walking = walk || checkpoints;
  auto report = all ? retained_work_observation{*all} : checkpoints ? retained_work_observation{*checkpoints}
              : walk ? retained_work_observation{*walk} : retained_work_observation{*collect};
  // The owner TU already established usable READY state. Do every scalar,
  // history/journal and held-LIMIT check before the first native snapshot.
  if (!valid_radius_scoring(options_.radius_scoring))
    return fail(err,errc::invalid_graph,0,"invalid workspace radius scoring policy");
  const auto bound_limit=walking && !checkpoints ? final_walk_step_capacity : 4;
  if (!count || count > 4 || !radius || !pair_cap || (!all && (!bound || bound > bound_limit)))
    return fail(err, errc::resource_limit, 0, all
      ? "retained ALL collection needs count1..4 and positive radius/pair cap" : walking
      ? checkpoints ? "retained checkpoint walk needs count1..4, max steps1..4 and positive radius/pair cap"
                    : "retained final walk needs count1..4, max steps1..64 and positive radius/pair cap"
      : "retained collection needs count1..4, max moves1..4 and positive radius/pair cap");
  if (fanout && fanout->radius_policy != fanout_radius_policy::fixed &&
      fanout->radius_policy != fanout_radius_policy::endpoint_depth)
    return fail(err,errc::invalid_graph,0,"invalid endpoint fanout radius policy");
  if (fanout && !valid_radius_scoring(fanout->operation.scoring))
    return fail(err,errc::invalid_graph,0,"invalid endpoint fanout scoring policy");
  const auto materialization=fanout ? fanout->materialization : fanout_materialization_options{};
  const bool parallel_walk=walking&&materialization.lanes>1;
  if (!materialization.lanes || materialization.lanes>4 ||
      (materialization.lanes>1 && (!materialization.work_bytes || !materialization.output_bytes)))
    return fail(err,errc::resource_limit,0,"fanout materialization needs lanes1..4; parallel requires COUNT1..4 and positive WORK/OUTPUT limits");
  if((materialization.source_policy!=radius_spr_source_policy::all_nodes&&
      materialization.source_policy!=radius_spr_source_policy::identical_sibling_leaves)||
     (!parallel_walk&&(materialization.packet_pairs||materialization.source_policy!=radius_spr_source_policy::all_nodes))||
     (materialization.packet_pairs&&(checkpoints?checkpoints->operation:walk->operation).selection!=radius_spr_walk_selection::random_uniform))
    return fail(err,errc::invalid_graph,0,"fanout scan needs B2..4; packets require uniform WALK and a valid source policy");
  const bool indexed = walking ? (materialization.lanes==1 && options_.radius_scoring == working_fitch_scoring::affected_ancestors) ||
      (fanout && materialization.lanes==1 && fanout->operation.scoring == working_fitch_scoring::affected_ancestors)
    : options_.radius_scoring == working_fitch_scoring::affected_ancestors;
  if (indexed && !options_.score_bytes)
    return fail(err,errc::resource_limit,0,"cached radius scans need a positive SCORE limit");
  if (fanout && ((fanout->radius_policy == fanout_radius_policy::fixed && !fanout->operation.radius) || !fanout->operation.pair_cap ||
      !fanout->operation.max_moves || fanout->operation.max_moves > radius_spr_rank_capacity))
    return fail(err, errc::resource_limit, 0, "endpoint fanout needs positive radius/pair cap and max moves1..50");
  if (walking && !validate_radius_spr_walk_selection(checkpoints ? checkpoints->operation : walk->operation, err))
    return false;
  uint64_t last_id{}, slots{1}, edges{}, candidates_count{}, ranks_count{}, candidate_bytes{}, rank_bytes{}, bytes{};
  uint64_t fanout_slots{}, fanout_ranks{}, fanout_bytes{};
  const auto replay_capacity = all ? pair_cap : bound;
  const auto candidate_cap = materialization.packet_pairs ? materialization.packet_pairs
    : fanout && fanout->operation.pair_cap > pair_cap ? fanout->operation.pair_cap : pair_cap;
  const uint64_t result_size = walking ? sizeof(radius_spr_walk_step) : sizeof(radius_spr_rank);
  if (!checked_add(start, count - 1, last_id) ||
      (!parallel_walk&&!checked_add(pair_cap, walking ? 1 : replay_capacity, slots)) ||
      (walking && !checked_mul(slots, bound, slots)) ||
      (fanout && !parallel_walk && (!checked_add(fanout->operation.pair_cap, fanout->operation.max_moves, fanout_slots) ||
                  !checked_add(slots, fanout_slots, slots))) ||
      !checked_mul(slots, 4, edges) || slots > uint64_t(__INT64_MAX__) || edges > uint64_t(__INT64_MAX__) ||
      slots > __SIZE_MAX__ / (2 * sizeof(uint64_t)) ||
      !checked_mul(count, candidate_cap, candidates_count) || candidates_count > __SIZE_MAX__ / sizeof(radius_spr_candidate) ||
      !checked_mul(candidates_count, sizeof(radius_spr_candidate), candidate_bytes) ||
      !checked_mul(count, replay_capacity, ranks_count) || ranks_count > __SIZE_MAX__ / result_size ||
      !checked_mul(ranks_count, result_size, rank_bytes) ||
      !checked_add(candidate_bytes, rank_bytes, bytes) || bytes > __SIZE_MAX__)
    return fail(err, errc::overflow, 0, "retained collection logical ID/history/journal plan overflows");
  if (fanout && (!checked_mul(count, fanout->operation.max_moves, fanout_ranks) ||
      !checked_mul(fanout_ranks, sizeof(radius_spr_rank), fanout_bytes) ||
      !checked_add(bytes, fanout_bytes, bytes) || bytes > __SIZE_MAX__))
    return fail(err, errc::overflow, 0, "walk endpoint fanout combined journal plan overflows");
  if (checkpoints) {
    checkpoints->copied_report_bytes = sizeof(checkpoints->level);
    if (!checked_add(bytes, checkpoints->copied_report_bytes, bytes) || bytes > __SIZE_MAX__)
      return fail(err, errc::overflow, 0, "checkpoint journal/copied-report plan overflows");
  }
  if (!valid_genome_access(options_.genome_access) || !valid_emission(options_.emission))
    return fail(err, errc::invalid_graph, 0, "invalid retained collection Fitch policy");
  if (!options_.workers || options_.workers > 64 || !options_.controller_bytes ||
      !options_.working_bytes || !options_.output_bytes || !options_.max_nodes || !options_.max_edges ||
      !options_.max_search_nodes || !options_.max_search_leaves || !options_.tile_sites)
    return fail(err, errc::resource_limit, 0, "invalid retained collection worker/graph/private budget plan");
  workspace_snapshot inventory{}; if (!list_objects(inventory, err)) return false;
  uint64_t per_job{}, private_limits{}, reservation{}, materialization_limits{};
  // inventory ALREADY includes the retained MERGE, and all public graphs/runs.
  if (!checked_add(options_.working_bytes, options_.output_bytes, per_job) ||
      (indexed && !checked_add(per_job,options_.score_bytes,per_job)) ||
      !checked_mul(count, per_job, private_limits) ||
      !checked_add(inventory.reserved_bytes, options_.output_bytes, reservation) ||
      !checked_add(reservation, options_.controller_bytes, reservation) ||
      !checked_add(reservation, private_limits, reservation) ||
      (materialization.lanes>1 &&
        (!checked_add(materialization.work_bytes,materialization.output_bytes,materialization_limits) ||
         !checked_mul(materialization_limits,materialization.lanes,materialization_limits) ||
         !checked_add(reservation,materialization_limits,reservation))))
    return fail(err, errc::overflow, 0, "retained collection aggregate reservation overflows");
  report.reserved_bytes = reservation;
  if (reservation > options_.aggregate_bytes)
    return fail(err, errc::resource_limit, 0, "retained collection held/private LIMITs exceed aggregate capacity");
  const auto cancelled = [&]() noexcept {
    if (!options_.cancellation.stop_requested()) return false;
    report.cancelled = true;
    fail(err, errc::unsupported, 0, "retained collection cancelled; accepted input prefix is retained");
    return true;
  };
  if (cancelled()) return false;

  memory_budget source_memory{options_.output_bytes}, controller{options_.controller_bytes};
  memory_budget working_memory[4]{memory_budget{options_.working_bytes}, memory_budget{options_.working_bytes},
                                 memory_budget{options_.working_bytes}, memory_budget{options_.working_bytes}};
  memory_budget assigned_memory[4]{memory_budget{options_.output_bytes}, memory_budget{options_.output_bytes},
                                  memory_budget{options_.output_bytes}, memory_budget{options_.output_bytes}};
  bool succeeded{};
  {
    graph source{};
    sampling_executor executor{};
    buffer<radius_spr_candidate> candidates{controller, true};
    buffer<radius_spr_report> unused_epochs{controller, true};
    buffer<radius_spr_rank> ranks{controller, true};
    buffer<radius_spr_walk_step> steps{controller, true};
    succeeded = [&]() noexcept {
      const load_options source_options{.memory=&source_memory, .storage=options_.storage, .workers=1,
        .max_nodes=options_.max_nodes, .max_edges=options_.max_edges};
      report.attempted = report.initial.attempted = true;
      auto started = clock_ns();
      report.initial.complete = merger.snapshot_prepared(source, source_options, report.initial.plan, err);
      report.initial.snapshot_ns = clock_ns() - started;
      if (!report.initial.complete) return false;
      report.initial.nodes = source.nodes.size(); report.initial.edges = source.edges.size();
      report.initial.mutations = source.mutations.size(); report.initial.alleles = source.alleles.size();
      if (cancelled()) return false;
      started = clock_ns();
      report.initial.validated = validate_semantics(source, source_options, err, &report.initial.validation);
      report.initial.validation_ns = clock_ns() - started;
      if (!report.initial.validated || cancelled()) return false;
      const sampling_batch_options batch_options{.memory=&controller, .workers=options_.workers,
        .aggregate_owned_bytes=options_.aggregate_bytes, .cancellation=options_.cancellation};
      const auto capacity=materialization.lanes>count ? size_t(materialization.lanes) : count;
      const bool ready = executor.initialize(capacity, batch_options, err);
      if (all) all->phase.runtime = executor.metrics();
      else if (checkpoints) checkpoints->phase.runtime = executor.metrics();
      else if (walk) walk->phase.runtime = executor.metrics();
      else collect->phase.runtime = executor.metrics();
      if (!ready || cancelled()) return false;
      object_handle unused[4]{};
      bool produced{};
      if (walking) {
        auto& phase = checkpoints ? checkpoints->phase : walk->phase;
        phase.sample_seed = sample_seed; phase.move_seed = move_seed; phase.start = start; phase.count = count;
        phase.radius = radius; phase.pair_cap = pair_cap; phase.max_steps = bound;
        phase.operation = checkpoints ? checkpoints->operation : walk->operation;
        feedback_step step{source, merger, controller, working_memory, assigned_memory,
                           executor, candidates, unused_epochs, ranks, nullptr, nullptr, reservation};
        step.walk_steps = &steps;
        step.fanout = fanout;
        step.sampling_policy = sampling_policy;
        step.root_policy = root_policy;
        step.emit_walk_baseline = emit_walk_baseline;
        if (checkpoints) {
          step.checkpoints = checkpoints;
          produced = spr_trees_impl(nullptr, nullptr, count, 0, start, 0, unused,
            nullptr, nullptr, nullptr, nullptr, err, &step, nullptr, &phase);
        } else {
          endpoint_step_observation endpoint{*walk}; step.descent = &endpoint;
          produced = spr_trees_impl(nullptr, nullptr, count, 0, start, 0, unused,
            nullptr, nullptr, nullptr, nullptr, err, &step, nullptr, &phase);
        }
        report.cancelled = report.cancelled || phase.cancelled;
      } else {
        auto& phase = all ? all->phase : collect->phase;
        phase.sample_seed = sample_seed; phase.start = start; phase.count = count;
        phase.radius = radius; phase.pair_cap = pair_cap; phase.max_moves = bound;
        feedback_step step{source, merger, controller, working_memory, assigned_memory,
                           executor, candidates, unused_epochs, ranks, nullptr, nullptr, reservation};
        step.acceptance = acceptance;
        if (all) {
          all_collect_observation collection{*all}; step.all = &collection;
          produced = spr_trees_impl(nullptr, nullptr, count, 0, start, 0, unused,
            nullptr, nullptr, nullptr, nullptr, err, &step, &phase);
        }
        else {
          collect_step_observation collection{*collect}; step.collect = &collection;
          produced = spr_trees_impl(nullptr, nullptr, count, 0, start, 0, unused,
            nullptr, nullptr, nullptr, nullptr, err, &step, &phase);
        }
        report.cancelled = report.cancelled || phase.cancelled;
      }
      // No second snapshot/publication: the retained owner keeps actual adds.
      report.completed = produced && !cancelled();
      return report.completed;
    }();
    // All deferred jobs, source-borrowing working owners and pending trials
    // have retired before the frozen generation/runtime/journals die here.
  }
  report.source_budget = spr_budget(source_memory); report.controller = spr_budget(controller);
  for (size_t i = 0; i < count; ++i) {
    report.working[i] = spr_budget(working_memory[i]); report.assigned[i] = spr_budget(assigned_memory[i]);
  }
  return succeeded;
}
bool workspace::collect_merger_fragments_impl(merge_dag& merger,
                                              resident_merger_fragments_all_report& report,
                                              error& err) noexcept {
  const size_t count = size_t(report.count);
  const auto start = report.start, radius = report.radius, cap = report.pair_cap;
  const auto& novelty = report.novelty.operation;
  if (!valid_radius_scoring(options_.radius_scoring))
    return fail(err,errc::invalid_graph,0,"invalid workspace radius scoring policy");
  const bool indexed = options_.radius_scoring == working_fitch_scoring::affected_ancestors;
  if (indexed && !options_.score_bytes)
    return fail(err,errc::resource_limit,0,"cached radius scans need a positive SCORE limit");
  if (novelty.novelty_penalty && !novelty.query_bytes)
    return fail(err,errc::resource_limit,0,"positive novelty penalty requires a private QUERY limit");
  if (!count || count > 4 || !radius || !cap)
    return fail(err,errc::resource_limit,0,"fragment ALL needs count1..4 and positive radius/pair cap");
  uint64_t last_id{}, slots{}, edge_slots{}, cells{}, candidates_bytes{}, ranks_bytes{}, bytes{};
  if (!checked_add(start,count-1,last_id) || !checked_mul(cap,2,slots) ||
      !checked_mul(slots,4,edge_slots) || edge_slots > uint64_t(__INT64_MAX__) ||
      slots > __SIZE_MAX__/(2*sizeof(uint64_t)) || !checked_mul(count,cap,cells) ||
      !checked_mul(cells,sizeof(radius_spr_candidate),candidates_bytes) ||
      !checked_mul(cells,sizeof(radius_spr_rank),ranks_bytes) ||
      !checked_add(candidates_bytes,ranks_bytes,bytes) || bytes > __SIZE_MAX__)
    return fail(err,errc::overflow,0,"fragment ALL logical ID/history/journal plan overflows");
  if (!valid_genome_access(options_.genome_access) || !valid_emission(options_.emission))
    return fail(err,errc::invalid_graph,0,"invalid fragment ALL Fitch policy");
  if (!options_.workers || options_.workers > 64 || !options_.controller_bytes || !options_.working_bytes ||
      !options_.output_bytes || !options_.max_nodes || !options_.max_edges || !options_.max_search_nodes ||
      !options_.max_search_leaves || !options_.tile_sites)
    return fail(err,errc::resource_limit,0,"invalid fragment ALL worker/graph/private budget plan");
  const graph* sources[4]{};
  for (size_t i = 0; i < count; ++i) {
    sources[i] = graph_view(report.sources[i],err); if (!sources[i]) { err.offset = i; return false; }
    const auto& source = *sources[i];
    if (objects_[report.sources[i].slot].kind != object_kind::anchored_fragment || !source.finalized ||
        !source.memory || source.root != 0 || source.nodes.size() < 2 ||
        source.edges.size() != source.nodes.size()-1 || source.nodes[0].kind != node_kind::ua ||
        source.nodes[0].incoming_count || source.nodes[0].outgoing_count != 1 ||
        !source.genome_storage.exact_equal(source.nodes[0].genome,source.nodes[0].genome))
      return fail(err,errc::invalid_graph,i,"fragment ALL requires an explicitly anchored finalized TREE with owned UA node0");
    if (source.nodes.size() > options_.max_nodes || source.edges.size() > options_.max_edges ||
        source.nodes.size() > options_.max_search_nodes)
      return fail(err,errc::resource_limit,i,"fragment ALL donor exceeds graph/search bounds");
    uint64_t leaves{};
    for (uint64_t n = 1; n < source.nodes.size(); ++n) {
      const auto& node = source.nodes[n];
      if (node.incoming_count != 1 || (node.outgoing_count && node.outgoing_count < 2))
        return fail(err,errc::invalid_graph,i,"fragment ALL requires single parents and branching real inner nodes");
      if (node.kind == node_kind::leaf && ++leaves > options_.max_search_leaves)
        return fail(err,errc::resource_limit,i,"fragment ALL donor exceeds search leaf bound");
    }
    uint64_t nodes{}, edges{};
    if (!checked_add(source.nodes.size(),slots,nodes) || nodes > uint64_t(__INT64_MAX__) ||
        nodes > __SIZE_MAX__/(2*sizeof(uint64_t)) ||
        !checked_add(source.edges.size(),edge_slots,edges) || edges > uint64_t(__INT64_MAX__))
      return fail(err,errc::overflow,i,"fragment ALL donor plus stable history overflows");
  }
  workspace_snapshot inventory{}; if (!list_objects(inventory,err)) return false;
  uint64_t per_job{}, private_limits{}, reservation{};
  // Retained MERGE and every borrowed donor LIMIT are ALREADY in inventory.
  if (!checked_add(options_.working_bytes,options_.output_bytes,per_job) ||
      (indexed && !checked_add(per_job,options_.score_bytes,per_job)) ||
      (novelty.novelty_penalty && !checked_add(per_job,novelty.query_bytes,per_job)) ||
      !checked_mul(count,per_job,private_limits) ||
      !checked_add(inventory.reserved_bytes,options_.controller_bytes,reservation) ||
      !checked_add(reservation,private_limits,reservation))
    return fail(err,errc::overflow,0,"fragment ALL aggregate reservation overflows");
  report.reserved_bytes = reservation;
  if (reservation > options_.aggregate_bytes)
    return fail(err,errc::resource_limit,0,"fragment ALL held/private LIMITs exceed aggregate capacity");
  if (options_.cancellation.stop_requested()) {
    report.cancelled = true;
    return fail(err,errc::unsupported,0,"fragment ALL cancelled; accepted input prefix is retained");
  }
  merge_partition_view novelty_view{};
  if (novelty.novelty_penalty) {
    if (!merger.capture_partition_view(novelty_view,err)) return false;
    report.novelty.captured = true; report.novelty.partition_prefix = novelty_view.partition_prefix;
  }
  memory_budget controller{options_.controller_bytes};
  memory_budget working[4]{memory_budget{options_.working_bytes},memory_budget{options_.working_bytes},
                          memory_budget{options_.working_bytes},memory_budget{options_.working_bytes}};
  memory_budget assigned[4]{memory_budget{options_.output_bytes},memory_budget{options_.output_bytes},
                           memory_budget{options_.output_bytes},memory_budget{options_.output_bytes}};
  const auto query_limit = novelty.novelty_penalty ? novelty.query_bytes : 0;
  memory_budget query[4]{memory_budget{query_limit},memory_budget{query_limit},memory_budget{query_limit},memory_budget{query_limit}};
  bool succeeded{};
  {
    sampling_executor executor{};
    buffer<radius_spr_candidate> candidates{controller,true}; buffer<radius_spr_rank> ranks{controller,true};
    buffer<radius_spr_report> epochs{controller,true};
    const sampling_batch_options options{.memory=&controller,.workers=options_.workers,
      .aggregate_owned_bytes=options_.aggregate_bytes,.cancellation=options_.cancellation};
    report.attempted = true;
    const bool ready = executor.initialize(count,options,err); report.phase.runtime = executor.metrics();
    if (ready) {
      all_collect_observation collection{report};
      feedback_step step{*sources[0],merger,controller,working,assigned,executor,candidates,epochs,ranks,
                         nullptr,nullptr,reservation};
      step.all = &collection; step.fragment_sources = sources; step.fragment_report = &report;
      if (novelty.novelty_penalty) {
        step.novelty_view = novelty_view;
        step.novelty = &report.novelty; step.novelty_memory = query;
      }
      report.phase.start = start; report.phase.count = count; report.phase.radius = radius; report.phase.pair_cap = cap;
      object_handle unused[4]{};
      succeeded = spr_trees_impl(nullptr,report.sources,count,0,start,0,unused,
        nullptr,nullptr,nullptr,nullptr,err,&step,&report.phase);
      report.cancelled = report.phase.cancelled;
    }
  }
  report.completed = succeeded;
  report.controller = spr_budget(controller);
  for (size_t i = 0; i < count; ++i) {
    report.working[i] = spr_budget(working[i]); report.assigned[i] = spr_budget(assigned[i]);
    if (novelty.novelty_penalty) report.novelty.query[i] = spr_budget(query[i]);
  }
  return succeeded;
}
bool workspace::trim_merger_output(merge_dag& merger, uint64_t source_bytes, graph& output,
    memory_budget& output_memory, resident_merger_trimmed_publish_report& report, error& err) noexcept {
  memory_budget source{source_bytes}, controller{options_.controller_bytes}, score{options_.score_bytes};
  bool succeeded{};
  {
    graph current{}; minimum_mutation_plan plan{};
    succeeded = [&]() noexcept {
      if (!prepare_current_source(merger,current,plan,options_,source,controller,
          report.snapshot,report.preparation,report.cancelled,err,
          "trimmed merger publication cancelled; no result published")) return false;
      const load_options output_options{.memory=&output_memory,.storage=options_.storage,.workers=1,
        .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
      const bool trimmed = plan.trim(output,output_options,report.trim,err,options_.cancellation);
      report.cancelled = report.cancelled || report.trim.cancelled;
      if (!trimmed) return false;
      report.output_nodes = output.nodes.size(); report.output_edges = output.edges.size();
      report.output_mutations = output.mutations.size(); report.output_alleles = output.alleles.size();
      auto verification_options = output_options; verification_options.memory = &score;
      const bool verified = plan.verify_trim(output,verification_options,report.verification,err,options_.cancellation);
      report.cancelled = report.cancelled || report.verification.cancelled;
      return verified;
    }();
  }
  // The published candidate owns all payload. Neither its SOURCE/plan nor the
  // independent verifier's scratch survives into the registry commit.
  const auto observe = [](const memory_budget& memory) noexcept -> resident_merge_budget {
    return {memory.limit(),memory.current(),memory.peak(),memory.scratch_peak(),
      memory.allocation_count(),memory.tracked_copy_bytes()};
  };
  report.source = observe(source); report.controller = observe(controller); report.score = observe(score);
  return succeeded;
}
bool workspace::observe_merger_objective(merge_dag& merger, uint64_t source_bytes,
    resident_current_objective_report& report, error& err) noexcept {
  report = {}; const auto began = clock_ns();
  const auto finish = [&](bool succeeded) noexcept {
    report.completed = succeeded; report.total_ns = clock_ns()-began;
    if (!succeeded) { report.problem = err.code; report.problem_offset = err.offset; }
    return succeeded;
  };
  if (!source_bytes || !options_.controller_bytes) {
    fail(err,errc::resource_limit,0,"CURRENT objective needs positive SOURCE/controller limits"); return finish(false);
  }
  workspace_snapshot inventory{}; if (!list_objects(inventory,err)) return finish(false);
  if (!checked_add(inventory.reserved_bytes,source_bytes,report.reserved_bytes) ||
      !checked_add(report.reserved_bytes,options_.controller_bytes,report.reserved_bytes)) {
    fail(err,errc::overflow,0,"CURRENT objective aggregate reservation overflows"); return finish(false);
  }
  if (report.reserved_bytes > options_.aggregate_bytes) {
    fail(err,errc::resource_limit,0,"CURRENT objective held/private LIMITs exceed aggregate capacity"); return finish(false);
  }
  if (options_.cancellation.stop_requested()) {
    report.cancelled = true;
    fail(err,errc::unsupported,0,"CURRENT objective cancelled; accepted public prefix is retained"); return finish(false);
  }
  memory_budget source{source_bytes}, controller{options_.controller_bytes};
  bool succeeded{};
  {
    graph current{}; minimum_mutation_plan plan{};
    report.attempted = true;
    succeeded = prepare_current_source(merger,current,plan,options_,source,controller,
      report.snapshot,report.preparation,report.cancelled,err,
      "CURRENT objective cancelled; accepted public prefix is retained");
    if (succeeded && options_.cancellation.stop_requested()) {
      report.cancelled = true; succeeded = false;
      fail(err,errc::unsupported,0,"CURRENT objective cancelled; accepted public prefix is retained");
    }
  }
  report.source = spr_budget(source); report.controller = spr_budget(controller);
  return finish(succeeded);
}
bool workspace::build_current_trees(merge_dag& merger, sampling_executor& executor,
    memory_budget& controller, memory_budget& source_memory, memory_budget* working_memory,
    memory_budget* tree_memory, working_tree** working, graph* trees, const size_t* rows,
    size_t size, uint64_t seed, uint64_t start, size_t count, uint64_t generation,
    resident_current_tree_report& observed, error& err, minimum_sampling_policy sampling_policy,
    tree_sampling_domain sampling_domain, fitch_verification_group* verification,
    mutation_record_root_policy root_policy,bool require_concrete) noexcept {
  observed = {}; observed.attempted = true; observed.count = size;
  for (size_t j = 0; j < size; ++j) {
    const auto i = rows[j]; auto& row = observed.rows[i]; row.active = true;
    row.id = start+generation*count+i; row.generation = generation;
  }
  const auto began = clock_ns();
  const auto cancelled = [&]() noexcept {
    if (!options_.cancellation.stop_requested()) return false;
    observed.cancelled = true;
    fail(err,errc::unsupported,0,generation
      ? "resident SPR cancelled at a synchronous boundary; no outputs published"
      : "CURRENT TREE preparation cancelled; accepted public prefix is retained");
    return true;
  };
  const bool completed = [&]() noexcept {
    graph current{}; minimum_mutation_plan plan{}; minimum_edge_weight_plan weight_plan{}; rf_sampling_plan rf_plan{};
    const auto message = generation ? "resident SPR cancelled at a synchronous boundary; no outputs published"
                                    : "CURRENT TREE preparation cancelled; accepted public prefix is retained";
    if (!prepare_current_source(merger,current,plan,options_,source_memory,controller,
          observed.snapshot,observed.preparation,observed.cancelled,err,message,sampling_policy,sampling_domain,
          &weight_plan,&observed.weight_preparation,&rf_plan,&observed.rf_preparation,root_policy)) return false;
    // Check the retained CURRENT representation before local assignment.
    // This is not evidence about broader observations on original donors.
    if(require_concrete&&!spr_publication_detail::admit_source(current,err,options_.cancellation))return false;
    tree_sampler sampler{};
    const bool bound = sampling_domain == tree_sampling_domain::minimum_edge_weight
      ? sampler.initialize(weight_plan,err) :
      (sampling_domain == tree_sampling_domain::minimum_rf_sum || sampling_domain == tree_sampling_domain::maximum_rf_sum)
        ? sampler.initialize(rf_plan,err) : sampler.initialize(plan,sampling_domain,err);
    if (!bound || cancelled()) return false;
    const load_options preparation_options{.memory=&controller,.storage=options_.storage,.workers=1,
      .max_nodes=options_.max_nodes,.max_edges=options_.max_edges,
      .root_boundary={&current.genome_storage,current.nodes[current.root].genome}};
    sampled_tree_view views[4]{}; sampling_job samples[4]{};
    for (size_t j = 0; j < size; ++j) {
      const auto i = rows[j]; auto& row = observed.rows[i];
      auto& sample = samples[j]; sample.id = row.id;
      sample.view = views+i; sample.mode = sampling_output_mode::source_view;
      sample.options = preparation_options; sample.options.memory = &working_memory[i];
    }
    observed.sampling_source_current_bytes = current.memory->current();
    observed.sampling_controller_current_bytes = controller.current();
    const bool sampled = executor.run(sampler,seed,samples,size,observed.sampling,err);
    for (size_t j = 0; j < size; ++j) {
      const auto i = rows[j]; auto& row = observed.rows[i]; const auto& sample = samples[j];
      row.sample_status = sample.status; row.sampling = sample.sampling; row.sample_validation = sample.validation;
      row.problem = sample.problem.code; row.problem_offset = sample.problem.offset;
    }
    observed.cancelled = observed.cancelled || observed.sampling.cancelled != 0;
    if (!sampled || cancelled()) return false;
    for (size_t j = 0; j < size; ++j) {
      const auto i = rows[j]; uint64_t leaves{};
      for (uint64_t n = 0; n < views[i].node_count(); ++n) leaves += views[i].node_payload(n).kind == node_kind::leaf;
      if (views[i].node_count() > options_.max_search_nodes || leaves > options_.max_search_leaves)
        return fail(err,errc::resource_limit,i,generation ? "refreshed whole sample exceeds search bounds"
                                                        : "CURRENT minimum sample exceeds search bounds");
    }
    graph projected[4]{}; working_fitch_job jobs[4]{}; bool temporary[4]{};
    struct temporary_cleanup {
      graph* projected; working_fitch_job* jobs; working_tree** working;
      bool* temporary; resident_current_tree_report& report;
      ~temporary_cleanup() {
        for (size_t i = 0; i < 4; ++i) jobs[i] = {};
        for (size_t i = 0; i < 4; ++i) if (temporary[i]) {
          projected[i].~graph(); ::new (static_cast<void*>(projected+i)) graph{};
          report.rows[i].temporary_working = working[i]->metrics;
          working[i]->~working_tree(); ::new (static_cast<void*>(working[i])) working_tree{};
        }
      }
    } cleanup{projected,jobs,working,temporary,observed};
    for (size_t j = 0; j < size; ++j) {
      const auto i = rows[j]; auto& row = observed.rows[i]; temporary[i] = true;
      auto options = preparation_options; options.memory = &working_memory[i];
      const auto started = clock_ns(); row.temporary_initialized = working[i]->initialize(views[i],options,err);
      row.temporary_initialize_ns = clock_ns()-started;
      if (!row.temporary_initialized) { row.problem = err.code; row.problem_offset = err.offset; return false; }
      auto& job = jobs[j]; job.id = start+i; job.input = working[i]; job.memory = tree_memory+i;
      job.options = options; job.options.memory = job.memory;
      job.algorithm = {options_.tile_sites,options_.max_active_sites,options_.max_node_site_work};
      job.algorithm.genome_access = options_.genome_access; job.algorithm.emission = options_.emission;
      job.algorithm.max_journal_entries = options_.max_journal_entries;
      job.mode = working_fitch_mode::compact_snapshot; job.leaf_access = working_fitch_leaf_access::point;
      job.projection = projected+i; job.output = trees+i;
    }
    if (verification && !verification->initialize(err)) return false;
    observed.assignment_source_current_bytes = current.memory->current();
    observed.assignment_controller_current_bytes = controller.current();
    const bool assigned = verification && verification->generate_count
      ? executor.run_working_fitch(jobs,size,verification->generation_lanes.data(),verification->generate_count,
          verification->lanes.data(),verification->verify_count ? verification->verify_count : 1,observed.assignment,err)
      : verification
        ? executor.run_working_fitch(jobs,size,verification->lanes.data(),verification->verify_count,observed.assignment,err)
        : executor.run_working_fitch(jobs,size,observed.assignment,err);
    for (size_t j = 0; j < size; ++j) {
      const auto i = rows[j]; const auto& job = jobs[j]; auto& row = observed.rows[i];
      if (verification) verification->capture(job,i,generation);
      row.assigned = job.status == sampling_job_status::succeeded;
      row.compact = job.compact; row.reassignment = job.reassignment; row.validation = job.validation;
      row.score = job.score; row.ua_score = job.ua_score;
      row.problem = job.problem.code; row.problem_offset = job.problem.offset;
      if (trees[i].finalized) { row.nodes = trees[i].nodes.size(); row.edges = trees[i].edges.size(); row.mutations = trees[i].mutations.size(); }
    }
    observed.cancelled = observed.cancelled || observed.assignment.cancelled != 0;
    return assigned && !cancelled();
  }(); // Snapshot, DP, views and TEMP WORK retire before any collector handoff.
  observed.complete = completed; observed.total_ns = clock_ns()-began;
  if (!completed) { observed.problem = err.code; observed.problem_offset = err.offset; }
  return completed;
}
bool workspace::collect_merger_random_iteration_impl(merge_dag& merger,uint64_t sample_id,
    const random_round_options& operation,uint64_t reservation,uint64_t& move_state,
    resident_random_iteration_report& report,error& err) noexcept {
  report={}; report.attempted=true; report.sample_id=sample_id; report.reserved_bytes=reservation;
  report.initial_rng_state=report.final_rng_state=move_state;
  const auto began=clock_ns();
  const auto stopped=[&]() noexcept {
    if (!options_.cancellation.stop_requested()) return false;
    report.cancelled=true;
    fail(err,errc::unsupported,sample_id,"random rounds cancelled; accepted public prefix is retained"); return true;
  };
  memory_budget controller{options_.controller_bytes},source{operation.source_bytes},assigned{options_.output_bytes};
  memory_budget working[4]{memory_budget{options_.working_bytes},memory_budget{0},memory_budget{0},memory_budget{0}};
  memory_budget tree_memory[4]{memory_budget{operation.tree_bytes},memory_budget{0},memory_budget{0},memory_budget{0}};
  bool completed{};
  {
    graph trees[4]{};
    completed=[&]() noexcept {
      const auto& materialization=operation.materialization;
      const bool parallel=materialization.lanes>1;
      sampling_executor retained_executor{};
      {
        sampling_executor serial_executor{};
        auto& executor=parallel?retained_executor:serial_executor;
        const auto generate=options_.fitch_generate_lanes,verify=options_.fitch_verify_lanes;
        const auto lanes=generate>verify ? generate : verify;
        fitch_verification_group verification{controller,options_,
          verify>1 ? &report.verification : nullptr,generate>1 ? &report.generation : nullptr};
        if (verify>1) { report.verification.lanes=verify; report.verification.lane_reserved_bytes=verify*options_.score_bytes; }
        if (generate>1) {
          report.generation.lanes=generate; report.generation.shared_lanes=lanes;
          report.generation.lane_reserved_bytes=lanes*options_.score_bytes;
        }
        const sampling_batch_options batch{.memory=&controller,.workers=options_.workers,
          .aggregate_owned_bytes=options_.aggregate_bytes,.cancellation=options_.cancellation};
        const auto capacity=parallel&&materialization.lanes>lanes?materialization.lanes:lanes;
        if (!executor.initialize(size_t(capacity),batch,err) || stopped()) return false;
        working_tree temporary[4]{}; working_tree* pointers[4]{temporary,temporary+1,temporary+2,temporary+3};
        const size_t rows[4]{0,1,2,3};
        report.prepared=build_current_trees(merger,executor,controller,source,working,tree_memory,pointers,trees,
          rows,1,operation.sample_seed,sample_id,1,0,report.initial,err,operation.sampling_policy,
          operation.sampling_domain,lanes>1 ? &verification : nullptr,operation.root_policy);
        report.cancelled=report.cancelled || report.initial.cancelled;
        if (!report.prepared || stopped()) return false;
      } // Source DP/views/TEMP WORK/GV owners retire; only the opted-in pool survives.
      const auto& baseline=trees[0];
      auto& baseline_record=report.baseline; const auto& original=report.initial.rows[0];
      baseline_record.attempted=baseline_record.verified=true;
      baseline_record.status=sampling_job_status::succeeded; baseline_record.score=original.score;
      baseline_record.ua_score=original.ua_score; baseline_record.nodes=baseline.nodes.size();
      baseline_record.edges=baseline.edges.size(); baseline_record.mutations=baseline.mutations.size();
      baseline_record.alleles=baseline.alleles.size(); baseline_record.compact_mutations=original.compact.mutations;
      buffer<uint64_t> sources{controller,true};
      if (baseline.nodes.size()>__SIZE_MAX__ || !sources.resize(size_t(baseline.nodes.size()),err)) return false;
      uint64_t source_count{};
      for (uint64_t i=0;i<baseline.nodes.size();++i)
        if (baseline.nodes[i].kind==node_kind::inner && i!=baseline.root) sources[size_t(source_count++)]=i;
      for (uint64_t i=0;i<baseline.nodes.size();++i)
        if (baseline.nodes[i].kind==node_kind::leaf) sources[size_t(source_count++)]=i;
      report.source_too_small=source_count<2 || baseline.nodes.size()<4;
      const auto draw=[&](uint64_t& state,uint64_t& draws,resident_random_proposal& proposal,
          uint64_t bound,uint64_t& result) noexcept {
        const auto threshold=(uint64_t{0}-bound)%bound;
        for (;;) {
          if (stopped()) return false;
          if (draws==__UINT64_MAX__)
            return fail(err,errc::overflow,sample_id,"random proposal RNG draw count overflows");
          if (!state) state=0x9e3779b97f4a7c15ULL;
          state^=state>>12; state^=state<<25; state^=state>>27;
          const uint64_t value=state*2685821657736338717ULL;
          ++draws; ++proposal.rng_draws;
          if (value>=threshold) { result=value%bound; return true; }
        }
      };
      const auto choose=[&](uint64_t bound,uint64_t& result) noexcept {
        return draw(move_state,report.rng_draws,report.last_proposal,bound,result);
      };
      const auto materialize=[&]() noexcept {
        auto& waves=report.materialization_waves;waves.lanes=materialization.lanes;
        waves.lane_reserved_bytes=materialization.lanes*(materialization.work_bytes+materialization.output_bytes);
        waves.initial_rng_state=waves.final_rng_state=move_state;
        const auto began=clock_ns();
        struct duration{uint64_t& value;uint64_t began;~duration(){value=clock_ns()-began;}} elapsed{waves.total_ns,began};
        struct bank {
          memory_budget work[4],assigned[4];graph snapshots[4]{},outputs[4]{};
          merge_preparation prepared[4]{};scored_spr_job jobs[4]{};
          scored_spr_pair pairs[4]{};scored_spr_proposal proposals[4]{};
          merge_preparation_job preparations[4]{};resident_random_materialization_report& report;
          bank(const random_materialization_options& o,resident_random_materialization_report& r)
            :work{memory_budget{o.work_bytes},memory_budget{o.lanes>1?o.work_bytes:0},memory_budget{o.lanes>2?o.work_bytes:0},memory_budget{o.lanes>3?o.work_bytes:0}},
             assigned{memory_budget{o.output_bytes},memory_budget{o.lanes>1?o.output_bytes:0},memory_budget{o.lanes>2?o.output_bytes:0},memory_budget{o.lanes>3?o.output_bytes:0}},report{r}{}
          void retire() noexcept {
            for(size_t i=0;i<4;++i){jobs[i]={};preparations[i]={};
              prepared[i].~merge_preparation();::new(static_cast<void*>(prepared+i))merge_preparation{};
              snapshots[i].~graph();::new(static_cast<void*>(snapshots+i))graph{};
              outputs[i].~graph();::new(static_cast<void*>(outputs+i))graph{};}
          }
          ~bank(){retire();for(size_t i=0;i<report.lanes;++i){
            const auto account=[](resident_parallel_budget_totals& r,const memory_budget& b){++r.owners;r.limit_bytes+=b.limit();r.current_bytes+=b.current();
              r.peak_upper_bound_bytes+=b.peak();r.scratch_peak_upper_bound_bytes+=b.scratch_peak();r.allocations+=b.allocation_count();r.tracked_copy_bytes+=b.tracked_copy_bytes();};
            account(report.working,work[i]);account(report.assigned,assigned[i]);}}
        } lanes{materialization,waves};
        while(report.attempted_pairs<operation.total_attempts&&report.generated<operation.max_alternatives&&!report.source_too_small){
          if(stopped())return false;
          lanes.retire();for(auto& l:waves.last)l={};waves.pending_proposal={};waves.last_generation_batch={};waves.last_preparation_batch={};
          uint64_t state=move_state,draws{};size_t count{};error planning{};resident_random_proposal partial{};
          for(;count<size_t(materialization.lanes)&&report.attempted_pairs+count<operation.total_attempts;++count){
            auto& p=waves.last[count].proposal;p.attempt=report.attempted_pairs+count+1;p.initial_rng_state=state;
            uint64_t index{};
            const bool source_drawn=draw(state,draws,p,source_count,index);
            if(source_drawn)p.src=sources[size_t(index)];
            if(!source_drawn||!draw(state,draws,p,baseline.nodes.size(),p.dst)){
              p.final_rng_state=state;p.problem=err.code;p.problem_offset=err.offset;partial=p;planning=err;
              waves.pending_proposal=p;waves.last[count]={};break;}
            p.final_rng_state=state;
          }
          waves.physical_rng_draws+=draws;waves.final_rng_state=state;waves.last_count=count;
          if(!count){report.last_proposal=partial;report.rng_draws+=partial.rng_draws;move_state=state;err=planning;return false;}
          ++waves.attempted;waves.physical_pairs+=count;
          for(size_t i=0;i<count;++i){const auto& p=waves.last[i].proposal;
            auto& j=lanes.jobs[i];j.id=p.attempt;j.incumbent=&baseline;j.snapshot=lanes.snapshots+i;j.output=lanes.outputs+i;
            lanes.pairs[i]={p.src,p.dst};j.proposals=lanes.proposals+i;j.proposal_capacity=1;
            load_options work_options{.memory=lanes.work+i,.storage=options_.storage,.workers=1,.max_nodes=options_.max_nodes,.max_edges=options_.max_edges,
              .root_boundary={&baseline.genome_storage,baseline.nodes[baseline.root].genome}};
            auto output_options=work_options;output_options.memory=lanes.assigned+i;
            fitch_options algorithm{options_.tile_sites,options_.max_active_sites,options_.max_node_site_work};algorithm.genome_access=options_.genome_access;
            algorithm.emission=options_.emission;algorithm.max_journal_entries=options_.max_journal_entries;
            j.options={.snapshot=work_options,.output=output_options,.algorithm=algorithm,.seed=p.final_rng_state,.max_attempts=1,
              .prescribed=lanes.pairs+i,.prescribed_count=1,.allow_binary_sibling_regraft=true};
          }
          error generation{};const bool generated=retained_executor.run_scored_spr(lanes.jobs,count,waves.last_generation_batch,generation);
          size_t preparation_count{};size_t preparation_rows[4]{};
          for(size_t i=0;i<count;++i){auto& l=waves.last[i];auto& j=lanes.jobs[i];l.proposal.status=j.status;
            l.proposal.problem=j.problem.code;l.proposal.problem_offset=j.problem.offset;
            if(j.status==scored_spr_status::exhausted){l.proposal.problem=lanes.proposals[i].code;l.proposal.problem_offset=lanes.proposals[i].offset;++waves.exhausted;}
            else if(j.status==scored_spr_status::scored){l.generated=true;++waves.generated;l.score=j.metrics.reassignment.score;l.ua_score=j.metrics.validation.ua_score;
              l.source_score=j.metrics.reassignment.source_score;l.nodes=lanes.outputs[i].nodes.size();l.edges=lanes.outputs[i].edges.size();l.mutations=lanes.outputs[i].mutations.size();}
            else if(j.status==scored_spr_status::failed)++waves.failed;else if(j.status==scored_spr_status::cancelled)++waves.cancelled;
            if(j.status==scored_spr_status::pending){l.proposal.problem=generation.code;l.proposal.problem_offset=generation.offset;}
            // Native scalar observations survive; every snapshot/source/options borrower retires before WORK reuse.
            j.incumbent=nullptr;j.snapshot=j.output=nullptr;j.options={};j.proposals=nullptr;j.proposal_capacity=0;
            lanes.snapshots[i].~graph();::new(static_cast<void*>(lanes.snapshots+i))graph{};
            if(l.generated){auto& p=lanes.preparations[preparation_count];p.id=l.proposal.attempt;p.source=lanes.outputs+i;p.output=lanes.prepared+i;
              p.options={.memory=lanes.work+i,.storage=options_.storage,.workers=1,.max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
              p.scope=merge_preparation_scope::structural;p.kind=merge_preparation_kind::complete;preparation_rows[preparation_count++]=i;}
          }
          error preparation{};bool prepared=true;
          if(preparation_count){++waves.preparation_attempted;prepared=retained_executor.run_merge_preparation(lanes.preparations,preparation_count,waves.last_preparation_batch,preparation);
            const auto& b=waves.last_preparation_batch;waves.preparation_submitted+=b.submitted;waves.preparation_succeeded+=b.succeeded;
            waves.preparation_failed+=b.failed;waves.preparation_cancelled+=b.cancelled;
            for(size_t k=0;k<preparation_count;++k){auto& l=waves.last[preparation_rows[k]];const auto& p=lanes.preparations[k];l.preparation_status=p.status;l.preparation=p.report;
              if(l.preparation.problem==errc::none&&p.problem.code!=errc::none){l.preparation.problem=p.problem.code;l.preparation.problem_offset=p.problem.offset;}
              if(p.status==merge_preparation_status::pending){l.preparation.problem=preparation.code;l.preparation.problem_offset=preparation.offset;}}}
          if(generated&&prepared)++waves.completed;
          for(size_t i=0;i<count;++i){auto& l=waves.last[i];const auto& j=lanes.jobs[i];l.observed=true;
            report.last_proposal=l.proposal;move_state=l.proposal.final_rng_state;report.rng_draws+=l.proposal.rng_draws;++report.attempted_pairs;
            if(j.status==scored_spr_status::exhausted){++report.rejected_pairs;continue;}
            auto& a=report.alternatives[report.generated];a.id=sample_id+1+report.generated;a.ordinal=report.generated;a.attempt=l.proposal.attempt;
            a.src=l.proposal.src;a.dst=l.proposal.dst;a.status=j.status;a.metrics=j.metrics;a.problem=l.proposal.problem;a.problem_offset=l.proposal.problem_offset;l.id=a.id;l.ordinal=a.ordinal;
            if(!l.generated){report.cancelled=report.cancelled||j.status==scored_spr_status::cancelled;
              if(a.status==scored_spr_status::pending)a.status=scored_spr_status::failed;
              err=j.status==scored_spr_status::pending?generation:j.problem;
              if(err.code==errc::none){
                fail(err,errc::unsupported,l.proposal.attempt,"random candidate cancelled before generation");
              }
              return false;
            }
            a.generated=true;++report.generated;a.score=l.score;a.ua_score=l.ua_score;
            if(a.score<original.score)++report.better;else if(a.score==original.score)++report.ties;else ++report.worse;
            if(l.preparation_status!=merge_preparation_status::succeeded){a.problem=l.preparation.problem;a.problem_offset=l.preparation.problem_offset;
              report.cancelled=report.cancelled||l.preparation_status==merge_preparation_status::cancelled;
              err={};if(l.preparation.problem!=errc::none)err={l.preparation.problem,l.preparation.problem_offset,"random structural preparation failed"};
              if(err.code==errc::none){
                fail(err,errc::unsupported,l.proposal.attempt,"random preparation cancelled before import");
              }
              return false;
            }
            if(stopped())return false;
            a.add_attempted=l.add_attempted=true;++report.public_add_attempts;
            const auto add_started=clock_ns();a.added=merger.add_prepared(lanes.prepared[i],l.prepared_add,err);a.add_ns=clock_ns()-add_started;l.added=a.added;
            if(!a.added){a.problem=err.code;a.problem_offset=err.offset;return false;}
            ++report.alternatives_added;
            if(report.generated==operation.max_alternatives){err={};return true;}
          }
          if(planning.code!=errc::none){report.last_proposal=partial;report.rng_draws+=partial.rng_draws;move_state=state;err=planning;return false;}
        }
        err={};return true;
      };
      if(parallel&&!report.source_too_small&&!materialize())return false;
      if(!parallel)
      for (uint64_t attempt=0; !report.source_too_small && attempt<operation.total_attempts &&
           report.generated<operation.max_alternatives; ++attempt) {
        if (stopped()) return false;
        auto& proposal=report.last_proposal; proposal={}; proposal.attempt=attempt+1;
        proposal.initial_rng_state=move_state;
        uint64_t source_index{},destination{};
        if (!choose(source_count,source_index) || !choose(baseline.nodes.size(),destination)) return false;
        proposal.src=sources[size_t(source_index)]; proposal.dst=destination;
        proposal.final_rng_state=move_state; ++report.attempted_pairs;
        graph snapshot{},output{};
        const scored_spr_pair pair{proposal.src,proposal.dst}; scored_spr_proposal native_proposal{};
        load_options work_options{.memory=working,.storage=options_.storage,.workers=1,
          .max_nodes=options_.max_nodes,.max_edges=options_.max_edges,
          .root_boundary={&baseline.genome_storage,baseline.nodes[baseline.root].genome}};
        auto output_options=work_options; output_options.memory=&assigned;
        fitch_options algorithm{options_.tile_sites,options_.max_active_sites,options_.max_node_site_work};
        algorithm.genome_access=options_.genome_access; algorithm.emission=options_.emission;
        algorithm.max_journal_entries=options_.max_journal_entries;
        scored_spr_job job{}; job.id=sample_id+1+report.generated;
        job.incumbent=&baseline; job.snapshot=&snapshot; job.output=&output;
        job.options={.snapshot=work_options,.output=output_options,.algorithm=algorithm,
          .seed=move_state,.max_attempts=1,.prescribed=&pair,.prescribed_count=1,
          .allow_binary_sibling_regraft=true};
        job.proposals=&native_proposal; job.proposal_capacity=1;
        const bool scored=score_spr_candidate(job,err,options_.cancellation);
        proposal.status=job.status; proposal.problem=job.problem.code; proposal.problem_offset=job.problem.offset;
        if (scored && job.status==scored_spr_status::exhausted) {
          proposal.problem=native_proposal.code; proposal.problem_offset=native_proposal.offset;
          ++report.rejected_pairs; continue;
        }
        auto& alternative=report.alternatives[report.generated];
        alternative.id=job.id; alternative.ordinal=report.generated; alternative.attempt=attempt+1;
        alternative.src=proposal.src; alternative.dst=proposal.dst; alternative.status=job.status;
        alternative.metrics=job.metrics; alternative.problem=job.problem.code; alternative.problem_offset=job.problem.offset;
        if (!scored) { report.cancelled=report.cancelled || job.status==scored_spr_status::cancelled; return false; }
        if (job.status!=scored_spr_status::scored)
          return fail(err,errc::invalid_graph,job.id,"random alternative lacks a scored native result");
        alternative.generated=true; ++report.generated;
        alternative.score=job.metrics.reassignment.score; alternative.ua_score=job.metrics.validation.ua_score;
        if (alternative.score<original.score) ++report.better;
        else if (alternative.score==original.score) ++report.ties;
        else ++report.worse;
        if (stopped()) return false;
        alternative.add_attempted=true; ++report.public_add_attempts;
        const auto add_started=clock_ns(); alternative.added=merger.add(output,err);
        alternative.add_ns=clock_ns()-add_started;
        if (!alternative.added) {
          alternative.problem=err.code; alternative.problem_offset=err.offset; return false;
        }
        ++report.alternatives_added;
      } // Each native WORK/snapshot and OUTPUT retires before the next pair.
      report.alternative_limit_reached=report.generated==operation.max_alternatives;
      report.attempt_limit_reached=report.attempted_pairs==operation.total_attempts;
      if (stopped()) return false;
      baseline_record.add_attempted=true; ++report.public_add_attempts;
      const auto add_started=clock_ns(); baseline_record.added=merger.add(baseline,err);
      baseline_record.add_ns=clock_ns()-add_started;
      if (!baseline_record.added) {
        baseline_record.problem=err.code; baseline_record.problem_offset=err.offset; return false;
      }
      ++report.baseline_added; return !stopped();
    }();
  } // The baseline TREE and every source/assignment borrower have retired.
  report.source=spr_budget(source); report.tree=spr_budget(tree_memory[0]);
  report.working=spr_budget(working[0]); report.assigned=spr_budget(assigned); report.controller=spr_budget(controller);
  if (report.last_proposal.attempt) report.last_proposal.final_rng_state=move_state;
  report.final_rng_state=move_state; report.completed=completed; report.total_ns=clock_ns()-began;
  if (!completed) { report.problem=err.code; report.problem_offset=err.offset; }
  return completed;
}
bool workspace::collect_merger_productive_impl(merge_dag& merger,
    resident_merger_auto_radii_report& report,resident_merger_auto_rounds_report& rounds,error& err,
    const detail::productive_checkpoint_sink* checkpoint_sink) noexcept {
  auto& common=report.last.common;auto& observed=rounds.productive;
  auto* const capture=options_.grammar_union_trace;
  const auto& operation=rounds.operation;const auto count=size_t(common.count);const auto start=common.start;
  const auto& ladder=operation.radii;auto policy=operation.productive;
  policy.radius=operation.selection.radius;
  if(operation.selection.pair_cap<policy.max_pairs)policy.max_pairs=operation.selection.pair_cap;
  observed.operation=policy;observed.attempted=true;observed.completed=false;observed.cancelled=false;
  observed.stop=radius_spr_optimizer_stop::none;observed.score_count=options_.workers;
  for(auto& row:observed.rows)row={};
  for(auto& budget:observed.score)budget={};
  const auto finite=[](uint64_t n) noexcept{return n&&n!=__UINT64_MAX__;};
  if(policy.edit_mode!=radius_spr_edit_mode::splice&&policy.edit_mode!=radius_spr_edit_mode::grammar)
    return fail(err,errc::invalid_graph,0,"invalid productive SPR edit mode");
  if(checkpoint_sink&&(!checkpoint_sink->accept||!finite(checkpoint_sink->reserved_bytes)))
    return fail(err,errc::invalid_graph,0,"productive checkpoint sink needs a callback and finite held limits");
  if(capture&&!capture->ready(err))return false;
  if(!count||count>4||!options_.workers||options_.workers>64||!finite(policy.radius)||
     !finite(policy.max_passes)||!finite(policy.max_commits)||!finite(policy.source_batch)||
     !finite(policy.max_source_visits)||!finite(policy.max_pairs)||!finite(policy.max_publication_work)||
     !ladder.max_stages||ladder.max_stages>64||(ladder.refresh_whole&&!ladder.refresh_source_bytes)||
     !options_.controller_bytes||!options_.working_bytes||
     !options_.score_bytes||!options_.output_bytes||!operation.source_bytes||!operation.initial_tree_bytes||
     !options_.max_search_nodes||!options_.max_search_leaves||!options_.tile_sites||
     !options_.max_active_sites||!options_.max_node_site_work||!options_.spr_numeric_source_records||
     !options_.spr_numeric_source_bytes||!options_.spr_numeric_source_work)
    return fail(err,errc::resource_limit,0,"productive sampled loop needs finite TREE limits and a bounded radius ladder");
  if((policy.neutral_pulses&&(!finite(policy.neutral_pulses)||!finite(policy.neutral_steps)||!finite(policy.neutral_pairs)))||
     (policy.max_radius&&(!finite(policy.max_radius)||policy.max_radius<policy.radius)))
    return fail(err,errc::invalid_graph,0,"productive sampled loop neutral/radius policy is invalid");
  if(!valid_genome_access(options_.genome_access)||!valid_emission(options_.emission))
    return fail(err,errc::invalid_graph,0,"productive sampled loop Fitch policy is invalid");
  const auto generation_lanes=options_.fitch_generate_lanes,verification_lanes=options_.fitch_verify_lanes;
  if(!generation_lanes||generation_lanes>64||!verification_lanes||verification_lanes>64||
     (generation_lanes>1&&options_.emission!=fitch_emission::transition_journal))
    return fail(err,errc::invalid_graph,0,"productive sampled loop generation/verification lanes are invalid");
  uint64_t last_id{},identities{},main_slots{};
  if(!checked_mul(count,ladder.max_stages,identities)||!checked_add(start,identities-1,last_id)||
     !checked_add(policy.max_commits,1,main_slots))
    return fail(err,errc::overflow,0,"productive sampled loop identity/growth window overflows");
  workspace_snapshot inventory{};if(!list_objects(inventory,err))return false;
  const auto fitch_lanes=generation_lanes>verification_lanes?generation_lanes:verification_lanes;
  const auto peak_lanes=fitch_lanes>options_.workers?fitch_lanes:options_.workers;
  uint64_t per_row{},row_limits{},score_limits{},reservation{};
  // These SCORE groups never overlap; all sampled TREEs remain alive through
  // ordered baseline and endpoint additions, including inactive siblings.
  if(!checked_add(options_.working_bytes,operation.initial_tree_bytes,per_row)||
     !checked_add(per_row,options_.output_bytes,per_row)||!checked_mul(count,per_row,row_limits)||
     !checked_mul(peak_lanes,options_.score_bytes,score_limits)||
     !checked_add(inventory.reserved_bytes,options_.controller_bytes,reservation)||
     !checked_add(reservation,ladder.refresh_whole&&ladder.refresh_source_bytes>operation.source_bytes
       ?ladder.refresh_source_bytes:operation.source_bytes,reservation)||
     !checked_add(reservation,row_limits,reservation)||!checked_add(reservation,score_limits,reservation)||
     (checkpoint_sink&&!checked_add(reservation,checkpoint_sink->reserved_bytes,reservation)))
    return fail(err,errc::overflow,0,"productive sampled loop aggregate reservation overflows");
  common.reserved_bytes=reservation;
  if(reservation>options_.aggregate_bytes)
    return fail(err,errc::resource_limit,0,"productive sampled loop held/private LIMITs exceed aggregate capacity");
  const auto cancelled=[&]() noexcept {
    if(!options_.cancellation.stop_requested())return false;
    common.cancelled=report.cancelled=observed.cancelled=true;
    fail(err,errc::unsupported,0,"productive sampled loop cancelled; accepted merge prefix is retained");return true;
  };
  if(cancelled())return false;
  memory_budget controller{options_.controller_bytes},source_memory{operation.source_bytes},
    refresh_memory{ladder.refresh_source_bytes};
  memory_budget working_memory[4]{memory_budget{options_.working_bytes},memory_budget{options_.working_bytes},
    memory_budget{options_.working_bytes},memory_budget{options_.working_bytes}};
  memory_budget tree_memory[4]{memory_budget{operation.initial_tree_bytes},memory_budget{operation.initial_tree_bytes},
    memory_budget{operation.initial_tree_bytes},memory_budget{operation.initial_tree_bytes}};
  memory_budget assigned_memory[4]{memory_budget{options_.output_bytes},memory_budget{options_.output_bytes},
    memory_budget{options_.output_bytes},memory_budget{options_.output_bytes}};
  const auto accumulate=[&](const radius_spr_optimizer_report& value) noexcept {
    auto next=observed.spent;auto& out=next;uint64_t publication{},numeric{};
    if(!checked_add(value.normalization_work,value.materialization_work,publication)||
       !checked_add(value.search.numeric_source_work,value.revalidation.numeric_source_work,numeric)||
       !checked_add(numeric,value.preparation.numeric_source_work,numeric)||
       !checked_add(numeric,value.normalization_preparation.numeric_source_work,numeric)||
       !checked_add(numeric,value.maintenance.work.numeric_source_work,numeric))
      return fail(err,errc::overflow,0,"productive sampled loop work observations overflow");
    uint64_t* targets[]{&out.commits,&out.strict_improvements,&out.neutral_commits,&out.source_visits,&out.pairs,
      &out.publication_work,&out.neutral_pulses,&out.neutral_pairs,&out.numeric_work,&out.optimizer_ns,
      &out.grammar_trials,&out.grammar_commits,&out.grammar_neutral_commits};
    const uint64_t values[]{value.accepted_moves,value.strict_improvements,value.neutral_commits,value.sources_visited,
      value.pairs_considered,publication,value.neutral_pulses_started,value.neutral_pairs_considered,numeric,value.total_ns,
      value.grammar_trials,value.grammar_commits,value.grammar_neutral_commits};
    for(size_t i=0;i<sizeof(values)/sizeof(*values);++i)
      if(!checked_add(*targets[i],values[i],*targets[i]))return fail(err,errc::overflow,i,"productive sampled loop observations overflow");
    observed.spent=next;return true;
  };
  bool succeeded{};
  {
    graph trees[4]{};working_tree temporary[4]{};
    working_tree* pointers[4]{temporary,temporary+1,temporary+2,temporary+3};
    bool active[4]{true,true,true,true},domain_complete[4]{},window_complete[4]{};
    bool score_overflow{};uint64_t radius=policy.radius;
    sampling_executor executor{};
    const auto capacity=peak_lanes>count?size_t(peak_lanes):count;
    succeeded=[&]() noexcept {
      if(!executor.initialize(capacity,{.memory=&controller,.workers=options_.workers,
          .aggregate_owned_bytes=options_.aggregate_bytes,.cancellation=options_.cancellation},err))return false;
      common.phase.runtime=executor.metrics();common.attempted=true;
      common.phase.sample_seed=operation.sample_seed;common.phase.start=start;common.phase.count=count;
      common.phase.radius=policy.radius;common.phase.pair_cap=policy.max_pairs;
      for(uint64_t stage=0;stage<ladder.max_stages;++stage){
        if(score_overflow||cancelled())return false;
        size_t rows[4]{},size{};for(size_t i=0;i<count;++i)if(active[i])rows[size++]=i;
        if(!size)break;
        auto& trace=report.stages[stage];trace.index=stage;trace.radius=radius;trace.active_count=size;
        trace.attempted=true;const auto stage_started=clock_ns();++report.attempted_stages;++observed.stages_started;
        struct stage_observation {
          resident_weighted_radius_trace& trace;const error& err;ogi::stop_token stop;uint64_t began;
          ~stage_observation(){trace.total_ns=clock_ns()-began;if(!trace.completed){
            trace.cancelled=stop.stop_requested();trace.problem=err.code;trace.problem_offset=err.offset;}}
        } stage_history{trace,err,options_.cancellation,stage_started};
        common.last={};observed.stop=radius_spr_optimizer_stop::none;
        for(size_t i=0;i<count;++i){observed.rows[i]={};observed.sample_ids[i]=observed.neutral_seeds[i]=0;
          common.baseline[i]={};common.phase.jobs[i]={};}
        for(size_t j=0;j<size;++j){const auto i=rows[j];trace.active[i]=true;
          domain_complete[i]=window_complete[i]=false;
          if(stage){trees[i].~graph();::new(static_cast<void*>(trees+i))graph{};}
        }
        resident_current_tree_report fresh{};auto& preparation=stage?fresh:rounds.initial;
        bool prepared{};
        {
          fitch_verification_group verification{controller,options_,verification_lanes>1?&report.last.verification:nullptr,
            generation_lanes>1?&report.last.generation:nullptr};
          prepared=build_current_trees(merger,executor,controller,stage?refresh_memory:source_memory,working_memory,tree_memory,pointers,
            trees,rows,size,stage?ladder.refresh_seed:operation.sample_seed,start,count,stage,preparation,err,operation.sampling_policy,
            operation.sampling_domain,fitch_lanes>1?&verification:nullptr,operation.root_policy,true);
        }
        common.cancelled=report.cancelled=observed.cancelled=preparation.cancelled;
        if(stage){
          auto& refresh=report.last_refresh;refresh={};refresh.attempted=true;refresh.complete=prepared;
          refresh.cancelled=preparation.cancelled;refresh.problem=preparation.problem;refresh.problem_offset=preparation.problem_offset;
          refresh.generation=stage;refresh.count=size;refresh.next_radius=radius;
          refresh.snapshot=preparation.snapshot;refresh.preparation=preparation.preparation;
          refresh.sampling=preparation.sampling;refresh.assignment=preparation.assignment;
          refresh.total_ns=preparation.total_ns;++report.refresh_attempts;if(prepared)++report.refresh_completed;
          for(size_t j=0;j<size;++j){const auto i=rows[j];const auto& from=preparation.rows[i];auto& to=refresh.rows[i];
            to.active=true;to.id=from.id;to.generation=stage;to.assigned=from.assigned;to.sample_status=from.sample_status;
            to.score=from.score;to.ua_score=from.ua_score;to.nodes=from.nodes;to.edges=from.edges;to.mutations=from.mutations;
            to.sampling=from.sampling;to.sample_validation=from.sample_validation;to.reassignment=from.reassignment;
            to.validation=from.validation;to.compact=from.compact;
          }
        }
        if(!prepared||cancelled())return false;
        // Defensive final-TREE admission before any irreversible stage add.
        for(size_t j=0;j<size;++j){const auto i=rows[j];
          if(trees[i].nodes.size()>options_.max_search_nodes)
            return fail(err,errc::resource_limit,i,"productive sampled TREE exceeds input search node bound");
          uint64_t leaves{};
          for(uint64_t n=0;n<trees[i].nodes.size();++n)
            if(trees[i].nodes[n].kind==node_kind::leaf&&++leaves>options_.max_search_leaves)
              return fail(err,errc::resource_limit,i,"productive sampled TREE exceeds input search leaf bound");
          if(!spr_publication_detail::admit_source(trees[i],err,options_.cancellation))return false;
          if(!stage){
            if(!selected_depth(trees[i],controller,report.depth[i],err))return false;
            if(!checked_mul(report.depth[i],2,report.radius_bound[i]))
              return fail(err,errc::overflow,i,"productive TREE radius bound overflows");
            if(policy.max_radius&&policy.max_radius<report.radius_bound[i])report.radius_bound[i]=policy.max_radius;
          }
        }
        worker_bank_provider provider{controller};ogi::owned_object_array<memory_budget> scores;
        buffer<radius_spr_optimizer_lane> lanes{controller,true};
        if(!provider.prepare(scores,options_.workers,err)||!lanes.resize(options_.workers,err))return false;
        for(size_t lane=0;lane<options_.workers;++lane){
          if(!provider.construct(scores,err,options_.score_bytes))return false;
          lanes[lane].memory=&scores[lane];
        }
        struct score_history {
          ogi::owned_object_array<memory_budget>& scores;resident_productive_loop_report& report;
          bool& failed;error& err;
          ~score_history(){for(size_t i=0;i<scores.size();++i){const auto value=spr_budget(scores[i]);auto& out=report.score[i];
            out.limit_bytes=value.limit_bytes;out.current_bytes=value.current_bytes;
            if(value.peak_bytes>out.peak_bytes)out.peak_bytes=value.peak_bytes;
            if(value.scratch_peak_bytes>out.scratch_peak_bytes)out.scratch_peak_bytes=value.scratch_peak_bytes;
            uint64_t allocations{},copies{};
            if(!checked_add(out.allocations,value.allocations,allocations)||!checked_add(out.tracked_copy_bytes,value.tracked_copy_bytes,copies)){
              failed=true;fail(err,errc::overflow,i,"productive sampled SCORE observations overflow");return;}
            out.allocations=allocations;out.tracked_copy_bytes=copies;
          }}
        } score_observation{scores,observed,score_overflow,err};
        grammar_union_trace_member members[4]{};
        uint64_t baseline_receipts[4]{};
        const load_options trace_snapshot{.storage=options_.storage,.workers=1,
          .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
        // All baselines import first, then final endpoints in logical row order.
        for(size_t j=0;j<size;++j){const auto i=rows[j];auto& baseline=common.baseline[i];baseline={};
          if(cancelled())return false;
          const auto& source=trees[i];const auto& from=preparation.rows[i];
          baseline.attempted=baseline.verified=true;baseline.status=sampling_job_status::succeeded;
          baseline.score=from.score;baseline.ua_score=from.ua_score;baseline.compact_mutations=from.compact.mutations;
          baseline.nodes=source.nodes.size();baseline.edges=source.edges.size();
          baseline.mutations=source.mutations.size();baseline.alleles=source.alleles.size();
          if(capture){
            auto& member=members[i];
            member={.role=grammar_union_trace_role::baseline,.merger_generation=merger_generation_,
              .stage=stage,.sample=from.id,.seed=stage?ladder.refresh_seed:operation.sample_seed,
              .TOTAL=from.score,.actual_ua=from.ua_score,.score_available=true};
            if(!capture->new_donor(member,err))return false;
          }
          baseline.add_attempted=true;++report.public_add_attempts;++trace.public_add_attempts;
          const auto began=clock_ns();
          const bool captured=capture?capture->add(merger,source,members[i],trace_snapshot,options_.cancellation,
            baseline.added,baseline_receipts[i],err):(baseline.added=merger.add(source,err));
          baseline.add_ns=clock_ns()-began;
          if(baseline.added){
            ++common.baseline_added;++common.whole_baselines_added;++report.baseline_added;++trace.baseline_added;
          }
          if(!captured){baseline.problem=err.code;baseline.problem_offset=err.offset;return false;}
          if(checkpoint_sink&&!checkpoint_sink->accept(checkpoint_sink->context,source,
              {detail::productive_checkpoint_kind::baseline,stage,from.id,from.score,from.ua_score},err)){
            if(err.code==errc::none)fail(err,errc::resource_limit,i,"productive baseline checkpoint capture refused");
            return false;
          }
        }
        bool any_next{},stage_changed{};
        for(size_t j=0;j<size;++j){const auto i=rows[j];auto& row=common.phase.jobs[i];auto& native=observed.rows[i];
          native={};row.id=start+stage*count+i;common.rows[i].whole=true;
          report.source_generation[i]=stage;trace.source_generation[i]=stage;
          if(cancelled())return false;
          working_tree main{};graph endpoint{};
          load_options source_options{.memory=&working_memory[i],.storage=options_.storage,.workers=1,
            .max_nodes=options_.max_nodes,.max_edges=options_.max_edges,
            .root_boundary={&trees[i].genome_storage,trees[i].nodes[trees[i].root].genome}};
          const auto began=clock_ns();row.initialized=main.initialize(trees[i],source_options,err,{main_slots});
          row.prepare_ns=clock_ns()-began;
          if(!row.initialized){row.working=main.metrics;row.status=row.search_status=sampling_job_status::failed;
            row.problem=err.code;row.problem_offset=err.offset;return false;}
          ++report.working_initializations[i];trace.initial_node_slots[i]=main.node_slots();
          auto current=policy;current.radius=radius;current.max_radius=radius;
          // ONE core owner searches the REMAINING authored radius window,
          // including wider unchanged domains, without a fresh allowance.
          for(uint64_t step=1;step<ladder.max_stages-stage&&current.max_radius<=report.radius_bound[i]/2;++step)
            current.max_radius*=2;
          uint64_t domain_radius=policy.radius;
          while(domain_radius<=report.radius_bound[i]/2)domain_radius*=2;
          const auto mix=[](uint64_t value) noexcept {value=(value^(value>>30))*0xbf58476d1ce4e5b9ULL;
            value=(value^(value>>27))*0x94d049bb133111ebULL;return value^(value>>31);};
          current.neutral_seed=mix(policy.neutral_seed^mix(row.id+0x9e3779b97f4a7c15ULL));
          observed.sample_ids[i]=row.id;observed.neutral_seeds[i]=current.neutral_seed;
          observed.operation=current;
          radius_spr_optimizer_job job{};job.working=&main;job.operation=current;
          job.algorithm={.tile_sites=options_.tile_sites,.max_active_sites=options_.max_active_sites,
            .max_node_site_work=options_.max_node_site_work,.genome_access=options_.genome_access,
            .emission=options_.emission,.max_journal_entries=options_.max_journal_entries,
            .trial_scoring=fitch_trial_scoring::sparse,.source_removal_reuse=true,.direct_sparse_build=true,
            .numeric_source_removal=true,.numeric_source_records=options_.spr_numeric_source_records,
            .numeric_source_bytes=options_.spr_numeric_source_bytes,.numeric_source_work=options_.spr_numeric_source_work};
          job.lanes=lanes.data();job.lane_count=options_.workers;job.output=&endpoint;
          job.output_options=source_options;job.output_options.memory=&assigned_memory[i];
          job.output_options.max_nodes=options_.max_nodes;
          job.accepted=options_.spr_optimizer_accepted;job.accepted_context=options_.spr_optimizer_accepted_context;
          struct donor_observer {
            grammar_union_trace* capture;
            const working_tree& tree;
            uint64_t donor{}, events{};
            radius_spr_optimizer_accepted_observer previous{};
            void* previous_context{};
            error problem{};

            static void accept(void* ctx,const radius_spr_optimizer_accepted_event& event) noexcept {
              auto& self=*static_cast<donor_observer*>(ctx);
              if(self.previous)self.previous(self.previous_context,event);
              if(self.problem.code==errc::none)
                (void)self.capture->record_move(self.donor,++self.events,self.tree,event,self.problem);
            }
            static void normalize(void* ctx,const radius_spr_optimizer_normalization_event& event) noexcept {
              auto& self=*static_cast<donor_observer*>(ctx);
              if(self.problem.code==errc::none)
                (void)self.capture->record_normalization(self.donor,++self.events,event,self.problem);
            }
            static bool ready(void* ctx,error& err) noexcept {
              auto& self=*static_cast<donor_observer*>(ctx);
              if(self.problem.code==errc::none)return true;
              err=self.problem;return false;
            }
          } donor_log{capture,main,members[i].donor,0,job.accepted,job.accepted_context};
          if(capture){
            auto& member=members[i];member.sample=row.id;
            if(!capture->begin_donor(member,baseline_receipts[i],main.root(),current,err))return false;
            job.accepted=donor_observer::accept;job.normalized=donor_observer::normalize;
            job.accepted_context=&donor_log;
          }
          const bool optimized=executor.run_radius_spr_optimizer(job,err);native=job.report;observed.stop=native.stop;
          row.status=row.search_status=job.status;row.problem=job.problem.code;row.problem_offset=job.problem.offset;
          row.search_ns=native.total_ns;row.reassignment=native.assignment;row.validation=native.verification;
          row.publication_ns=native.publication_ns;row.working=main.metrics;trace.final_node_slots[i]=main.node_slots();
          if(!accumulate(native))return false;
          common.cancelled=report.cancelled=observed.cancelled=native.cancelled;
          if(!optimized){if(job.problem.code!=errc::none)err=job.problem;return false;}
          if(capture&&!donor_observer::ready(&donor_log,err))return false;
          if(!native.published||!native.score_known||!endpoint.finalized||native.initial_score!=preparation.rows[i].score||
             native.initial_ua_score!=preparation.rows[i].ua_score||native.assignment.score!=native.score||
             native.assignment.ua_score!=native.ua_score||native.verification.score!=native.score||native.verification.ua_score!=native.ua_score)
            return fail(err,errc::invalid_graph,i,"productive sampled endpoint differs from verified baseline/current TOTAL+UA");
          row.publication_status=sampling_job_status::succeeded;
          if(cancelled())return false;
          const bool changed=native.accepted_moves||native.normalization_contractions;
          auto& member=members[i];member.role=grammar_union_trace_role::endpoint;
          member.TOTAL=native.score;member.actual_ua=native.ua_score;
          uint64_t endpoint_receipt{};
          if(changed){auto& record=common.last.jobs[i].assignment;record={};common.last.jobs[i].eligible=true;
            record.attempted=record.verified=true;record.status=sampling_job_status::succeeded;
            record.score=native.score;record.ua_score=native.ua_score;record.nodes=endpoint.nodes.size();record.edges=endpoint.edges.size();
            record.mutations=endpoint.mutations.size();record.alleles=endpoint.alleles.size();record.assignment_ns=native.publication_ns;
            record.add_attempted=true;++report.public_add_attempts;++trace.public_add_attempts;
            const auto added_at=clock_ns();
            const bool captured=capture?capture->add(merger,endpoint,member,trace_snapshot,options_.cancellation,
              record.added,endpoint_receipt,err):(record.added=merger.add(endpoint,err));
            record.add_ns=clock_ns()-added_at;
            if(record.added){
              ++common.last.added;++common.alternatives_added;++common.alternatives_added_per_row[i];
              ++common.whole_alternatives_added;++report.alternatives_added;++trace.alternatives_added;
            }
            if(!captured){record.problem=err.code;record.problem_offset=err.offset;return false;}
          }
          if(capture&&!capture->end_donor(member,endpoint_receipt,endpoint,native.accepted_moves,
               native.normalization_contractions,err))return false;
          if(checkpoint_sink&&!checkpoint_sink->accept(checkpoint_sink->context,endpoint,
              {detail::productive_checkpoint_kind::endpoint,stage,row.id,native.score,native.ua_score},err)){
            if(err.code==errc::none)fail(err,errc::resource_limit,i,"productive endpoint checkpoint capture refused");
            return false;
          }
          ++report.completed_per_row[i];
          domain_complete[i]=native.converged&&native.effective_radius>=domain_radius;
          window_complete[i]=native.converged&&native.effective_radius>=current.max_radius&&!domain_complete[i];
          stage_changed|=changed;active[i]=radius<=report.radius_bound[i]/2;
        }
        // A stage-level qualifying change refreshes ALL next-active whole
        // rows, preserving the declared COUNT rather than only winning rows.
        for(size_t j=0;j<size;++j){const auto i=rows[j];
          active[i]&=ladder.refresh_whole&&stage_changed;
          report.row_complete[i]=!active[i]&&observed.rows[i].converged;any_next|=active[i];}
        trace.completed=true;trace.total_ns=clock_ns()-stage_started;
        ++report.completed_stages;++observed.stages_completed;
        if(!any_next){
          bool all_bound=true,any_window{};
          for(size_t i=0;i<count;++i){all_bound&=domain_complete[i];any_window|=window_complete[i];}
          report.radius_bound_reached=all_bound;report.stage_limit_reached=any_window&&!all_bound;break;
        }
        if(stage+1==ladder.max_stages){report.stage_limit_reached=true;break;}
        if(!checked_mul(radius,2,radius))return fail(err,errc::overflow,stage,"productive sampled ladder radius overflows");
      }
      if(score_overflow)return false;
      observed.completed=true;return true;
    }();
  }
  report.completed=common.completed=succeeded;
  common.controller=spr_budget(controller);rounds.initial_source=spr_budget(source_memory);
  if(ladder.refresh_whole)report.refresh_source=spr_budget(refresh_memory);
  for(size_t i=0;i<count;++i){rounds.initial_trees[i]=spr_budget(tree_memory[i]);
    common.working[i]=spr_budget(working_memory[i]);common.assigned[i]=spr_budget(assigned_memory[i]);}
  if(!succeeded&&options_.cancellation.stop_requested())common.cancelled=report.cancelled=observed.cancelled=true;
  return succeeded;
}

bool workspace::collect_merger_auto_impl(merge_dag& merger,
    resident_merger_auto_all_report& report, error& err, resident_merger_auto_best_report* weighted,
    resident_merger_auto_radii_report* radii, resident_merger_auto_rounds_report* rounds) noexcept {
  const auto count = size_t(report.count); const auto& operation = report.operation;
  const auto start = report.start, cap = operation.pair_cap;
  const auto& novelty = report.novelty.operation;
  const bool all_moves = rounds && rounds->operation.move_policy == automatic_move_policy::all_profitable;
  auto* ranked = all_moves ? nullptr : weighted;
  if (weighted && !valid_weighted_policy(weighted->operation))
    return fail(err,errc::invalid_graph,0,"invalid weighted cost policy or reference raw domain");
  if (rounds && ((rounds->operation.move_policy==automatic_move_policy::reference_weighted_best) !=
      (weighted && weighted->operation.cost_policy==weighted_cost_policy::reference_nodes)))
    return fail(err,errc::invalid_graph,0,"reference automatic policy requires reference node scoring");
  const bool query_enabled = ranked ? ranked->operation.novelty_coefficient != 0 : novelty.novelty_penalty != 0;
  const auto query_limit = ranked ? ranked->operation.query_bytes : novelty.query_bytes;
  const auto scan_lanes = weighted ? weighted->operation.scan_lanes : uint64_t{1};
  const auto evaluation_lanes = weighted ? weighted->operation.evaluation_lanes : uint64_t{1};
  if (!valid_radius_scoring(options_.radius_scoring))
    return fail(err,errc::invalid_graph,0,"invalid workspace radius scoring policy");
  const bool indexed_serial = scan_lanes == 1 && options_.radius_scoring == working_fitch_scoring::affected_ancestors;
  if (indexed_serial && !options_.score_bytes)
    return fail(err,errc::resource_limit,0,"cached radius scans need a positive SCORE limit");
  const bool verify_current = rounds || (radii && radii->operation.refresh_whole);
  const auto verify_lanes = verify_current ? options_.fitch_verify_lanes : uint64_t{1};
  const auto generate_lanes = verify_current ? options_.fitch_generate_lanes : uint64_t{1};
  const auto phase_lanes=generate_lanes>verify_lanes ? generate_lanes : verify_lanes;
  if (!generate_lanes || generate_lanes>64 || (generate_lanes>1 && !options_.score_bytes))
    return fail(err,errc::resource_limit,0,"CURRENT generation needs lanes1..64 and a positive private SCORE limit");
  if (generate_lanes>1 && options_.emission!=fitch_emission::transition_journal)
    return fail(err,errc::unsupported,0,"parallel generation requires transition journal emission");
  if (!verify_lanes || verify_lanes>64 || (verify_lanes>1 && !options_.score_bytes))
    return fail(err,errc::resource_limit,0,"CURRENT verification needs lanes1..64 and a positive private SCORE limit");
  if (!scan_lanes || scan_lanes > 64 || (scan_lanes > 1 && !options_.score_bytes))
    return fail(err,errc::resource_limit,0,"weighted scans need lanes1..64 and a positive parallel SCORE limit");
  if (!evaluation_lanes || evaluation_lanes>4 || (evaluation_lanes>1 &&
      ((!ranked && !all_moves) ||
       !weighted->operation.evaluation_work_bytes || !weighted->operation.evaluation_output_bytes)))
    return fail(err,errc::resource_limit,0,"candidate waves need weighted or strict ALL COUNT1..4, lanes2..4 and positive private limits");
  if (radii && (!radii->operation.max_stages || radii->operation.max_stages > 64 || operation.radius != 2))
    return fail(err,errc::resource_limit,0,"weighted radius ladder needs max stages1..64 and initial radius2");
  if (radii && radii->operation.refresh_whole && !radii->operation.refresh_source_bytes)
    return fail(err,errc::resource_limit,0,"whole refresh needs a positive shared SOURCE limit");
  if (all_moves && (!weighted || operation.novelty.novelty_penalty ||
      weighted->operation.parsimony_coefficient != 1 || weighted->operation.novelty_coefficient ||
      weighted->operation.delta_ceiling != -1 || weighted->operation.all_scored || weighted->operation.max_moves))
    return fail(err,errc::invalid_graph,0,"automatic ALL requires canonical strict unweighted scoring and disabled novelty");
  if (rounds && rounds->operation.move_policy==automatic_move_policy::exhaustive_weighted &&
      (!ranked || !ranked->operation.novelty_coefficient || operation.novelty.novelty_penalty))
    return fail(err,errc::invalid_graph,0,"exhaustive weighted requires a nonzero node coefficient and disabled positive ALL novelty");
  if (ranked && (operation.novelty.novelty_penalty || !ranked->operation.max_moves || ranked->operation.max_moves > weighted_move_capacity))
    return fail(err,errc::invalid_graph,0,"weighted best needs K1..50 and no simultaneous positive ALL policy");
  if (query_enabled && !query_limit)
    return fail(err,errc::resource_limit,0,weighted ? "weighted novelty requires a private QUERY limit"
                                                : "positive novelty penalty requires a private QUERY limit");
  if (!count || count > 4 || !operation.radius || !cap || !operation.min_leaves || operation.max_leaves < operation.min_leaves)
    return fail(err,errc::resource_limit,0,"automatic ALL needs count1..4, positive radius/cap and valid leaf bounds");
  uint64_t last_id{}, slots{}, edge_slots{}, cells{}, candidates_bytes{}, ranks_bytes{}, bytes{};
  if (!checked_add(start,count-1,last_id) || !checked_mul(cap,2,slots) ||
      (ranked && !checked_add(slots,ranked->operation.max_moves,slots)) ||
      (radii && !checked_mul(slots,radii->operation.max_stages,slots)) ||
      !checked_mul(slots,4,edge_slots) || edge_slots > uint64_t(__INT64_MAX__) ||
      slots > __SIZE_MAX__/(2*sizeof(uint64_t)) || !checked_mul(count,cap,cells) ||
      !checked_mul(cells,sizeof(radius_spr_candidate),candidates_bytes) ||
      !checked_mul(cells,sizeof(radius_spr_rank),ranks_bytes) ||
      !checked_add(candidates_bytes,ranks_bytes,bytes) || bytes > __SIZE_MAX__)
    return fail(err,errc::overflow,0,"automatic ALL logical ID/history/journal plan overflows");
  if (radii && radii->operation.refresh_whole &&
      (!checked_mul(radii->operation.max_stages,count,last_id) || !checked_add(start,last_id-1,last_id)))
    return fail(err,errc::overflow,0,"whole refresh advertised sampling identities overflow");
  if (!valid_genome_access(options_.genome_access) || !valid_emission(options_.emission))
    return fail(err,errc::invalid_graph,0,"invalid automatic ALL Fitch policy");
  if (!options_.workers || options_.workers > 64 || !options_.controller_bytes || !options_.working_bytes ||
      !options_.output_bytes || !options_.max_nodes || !options_.max_edges || !options_.max_search_nodes ||
      !options_.max_search_leaves || !options_.tile_sites)
    return fail(err,errc::resource_limit,0,"invalid automatic ALL worker/graph/private budget plan");
  const graph* inputs[4]{};
  for (size_t i = 0; !rounds && i < count; ++i) {
    inputs[i] = graph_view(report.sources[i],err); if (!inputs[i]) { err.offset = i; return false; }
    const auto& g = *inputs[i];
    if (objects_[report.sources[i].slot].kind != object_kind::fitch_tree)
      return fail(err,errc::invalid_graph,i,"automatic ALL requires already assigned owned Fitch TREEs");
    if (!g.finalized || !g.memory || g.root >= g.nodes.size() || g.nodes.size() > options_.max_nodes || g.edges.size() > options_.max_edges)
      return fail(err,errc::resource_limit,i,"automatic ALL source exceeds graph bounds");
    uint64_t nodes{}, edges{};
    if (!checked_add(g.nodes.size(),slots,nodes) || nodes > uint64_t(__INT64_MAX__) ||
        nodes > __SIZE_MAX__/(2*sizeof(uint64_t)) || !checked_add(g.edges.size(),edge_slots,edges) || edges > uint64_t(__INT64_MAX__))
      return fail(err,errc::overflow,i,"automatic ALL source plus stable history overflows");
  }
  workspace_snapshot inventory{}; if (!list_objects(inventory,err)) return false;
  uint64_t per_row{}, limits{}, reservation{}, lane_limits{}, verify_limits{}, evaluation_limits{};
  if (phase_lanes>1 && !checked_mul(phase_lanes,options_.score_bytes,verify_limits))
    return fail(err,errc::overflow,0,"CURRENT verification lane LIMITs overflow");
  if (scan_lanes > 1 && (!checked_add(options_.working_bytes,options_.score_bytes,lane_limits) ||
      !checked_mul(lane_limits,scan_lanes,lane_limits)))
    return fail(err,errc::overflow,0,"parallel scan lane LIMITs overflow");
  if (evaluation_lanes>1 &&
      (!checked_add(weighted->operation.evaluation_work_bytes,weighted->operation.evaluation_output_bytes,evaluation_limits) ||
       !checked_mul(evaluation_limits,evaluation_lanes,evaluation_limits)))
    return fail(err,errc::overflow,0,"evaluation lane LIMITs overflow");
  if (!checked_add(options_.output_bytes,options_.working_bytes,per_row) ||
      !checked_add(per_row,options_.output_bytes,per_row) ||
      (indexed_serial && !checked_add(per_row,options_.score_bytes,per_row)) ||
      (query_enabled && !checked_add(per_row,query_limit,per_row)) ||
      !checked_mul(count,per_row,limits) ||
      !checked_add(inventory.reserved_bytes,options_.controller_bytes,reservation) || !checked_add(reservation,limits,reservation) ||
      !checked_add(reservation,lane_limits,reservation) ||
      !checked_add(reservation,verify_limits,reservation) ||
      !checked_add(reservation,evaluation_limits,reservation) ||
      (radii && radii->operation.refresh_whole && !checked_add(reservation,radii->operation.refresh_source_bytes,reservation)) ||
      (rounds && (!checked_mul(count,rounds->operation.initial_tree_bytes,limits) ||
        !checked_add(reservation,limits,reservation) || !checked_add(reservation,rounds->operation.source_bytes,reservation))))
    return fail(err,errc::overflow,0,"automatic ALL aggregate reservation overflows");
  report.reserved_bytes = reservation;
  if (weighted && scan_lanes > 1) {
    weighted->parallel.lanes = scan_lanes; weighted->parallel.lane_reserved_bytes = lane_limits;
  }
  if (weighted && verify_lanes>1) {
    weighted->verification.lanes=verify_lanes;
    weighted->verification.lane_reserved_bytes=verify_lanes*options_.score_bytes;
  }
  if (weighted && generate_lanes>1) {
    weighted->generation.lanes=generate_lanes;
    weighted->generation.shared_lanes=phase_lanes;
    weighted->generation.lane_reserved_bytes=verify_limits;
  }
  if (reservation > options_.aggregate_bytes)
    return fail(err,errc::resource_limit,0,"automatic ALL held/private LIMITs exceed aggregate capacity");
  const auto cancelled = [&]() noexcept {
    if (!options_.cancellation.stop_requested()) return false;
    report.cancelled = true;
    fail(err,errc::unsupported,0,"automatic ALL cancelled; accepted input prefix is retained"); return true;
  };
  if (cancelled()) return false;
  merge_partition_view novelty_view{};
  if (query_enabled && !radii) {
    if (!merger.capture_partition_view(novelty_view,err)) return false;
    if (weighted) { weighted->captured = true; weighted->partition_prefix = novelty_view.partition_prefix; }
    else { report.novelty.captured = true; report.novelty.partition_prefix = novelty_view.partition_prefix; }
  }
  memory_budget controller{options_.controller_bytes};
  memory_budget extracted[4]{memory_budget{options_.output_bytes},memory_budget{options_.output_bytes},
    memory_budget{options_.output_bytes},memory_budget{options_.output_bytes}};
  memory_budget working[4]{memory_budget{options_.working_bytes},memory_budget{options_.working_bytes},
    memory_budget{options_.working_bytes},memory_budget{options_.working_bytes}};
  memory_budget assigned[4]{memory_budget{options_.output_bytes},memory_budget{options_.output_bytes},
    memory_budget{options_.output_bytes},memory_budget{options_.output_bytes}};
  const auto actual_query_limit = query_enabled ? query_limit : 0;
  memory_budget query[4]{memory_budget{actual_query_limit},memory_budget{actual_query_limit},memory_budget{actual_query_limit},memory_budget{actual_query_limit}};
  memory_budget refresh_memory{radii && radii->operation.refresh_whole ? radii->operation.refresh_source_bytes : 0};
  memory_budget initial_source{rounds ? rounds->operation.source_bytes : 0};
  const auto initial_limit = rounds ? rounds->operation.initial_tree_bytes : 0;
  memory_budget initial_memory[4]{memory_budget{initial_limit},memory_budget{initial_limit},
    memory_budget{initial_limit},memory_budget{initial_limit}};
  bool succeeded{};
  {
    parallel_scan_group parallel{controller,options_,weighted};
    fitch_verification_group verification{controller,options_,
      weighted && verify_lanes>1 ? &weighted->verification : nullptr,
      weighted && generate_lanes>1 ? &weighted->generation : nullptr};
    graph initial_trees[4]{}, fragments[4]{}; const graph* sources[4]{}; bool proper[4]{};
    evaluation_wave_group evaluation{controller,weighted};
    sampling_executor executor{};
    const auto initialize_executor = [&]() noexcept {
      const sampling_batch_options options{.memory=&controller,.workers=options_.workers,
        .aggregate_owned_bytes=options_.aggregate_bytes,.cancellation=options_.cancellation};
      const auto scan_capacity = scan_lanes > count ? size_t(scan_lanes) : count;
      const auto phase_capacity = phase_lanes > scan_capacity ? size_t(phase_lanes) : scan_capacity;
      const auto capacity = evaluation_lanes > phase_capacity ? size_t(evaluation_lanes) : phase_capacity;
      const bool ready = executor.initialize(capacity,options,err); report.phase.runtime = executor.metrics();
      return ready && !cancelled();
    };
    succeeded = [&]() noexcept {
      if (rounds) {
        if (!initialize_executor()) return false;
        working_tree temporary[4]{}; working_tree* pointers[4]{temporary,temporary+1,temporary+2,temporary+3};
        const size_t rows[4]{0,1,2,3};
        const bool prepared = build_current_trees(merger,executor,controller,initial_source,
          working,initial_memory,pointers,initial_trees,rows,count,rounds->operation.sample_seed,
          start,count,0,rounds->initial,err,rounds->operation.sampling_policy,rounds->operation.sampling_domain,
          phase_lanes>1 ? &verification : nullptr,rounds->operation.root_policy);
        report.cancelled = report.cancelled || rounds->initial.cancelled;
        if (!prepared || cancelled()) return false;
        // Private entry: these are verified owned outputs of the real builder.
        // External callers still require public fitch_tree handles.
        for (size_t i = 0; i < count; ++i) {
          inputs[i] = initial_trees+i; const auto& g = initial_trees[i];
          uint64_t nodes{}, edges{};
          if (!checked_add(g.nodes.size(),slots,nodes) || nodes > uint64_t(__INT64_MAX__) ||
              nodes > __SIZE_MAX__/(2*sizeof(uint64_t)) || !checked_add(g.edges.size(),edge_slots,edges) || edges > uint64_t(__INT64_MAX__))
            return fail(err,errc::overflow,i,"automatic private TREE plus stable history overflows");
        }
        rounds->iterations[rounds->attempted_iterations-1].collector_entered = true;
      }
      report.attempted = true;
      for (size_t i = 0; i < count; ++i) {
        if (cancelled()) return false;
        auto& row = report.rows[i]; row.before_switch = operation.iteration < operation.switch_after;
        anchored_source atlas{};
        const load_options atlas_options{.memory=&controller,.storage=options_.storage,.workers=1,
          .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
        auto started = clock_ns();
        row.atlas_prepared = atlas.initialize(*inputs[i],report.sources[i].generation,atlas_options,err);
        row.atlas_ns = clock_ns()-started; row.atlas = atlas.metrics();
        if (!row.atlas_prepared || cancelled()) return false;
        anchor_handle anchor{};
        if (!row.before_switch && !atlas.select_clade(operation.selection_seed,start+i,operation.min_leaves,
              operation.max_leaves,anchor,row.selection,err)) return false;
        row.no_eligible = !row.before_switch && row.selection.no_eligible;
        row.proper = row.selection.selected && !row.selection.full_tree;
        row.whole = !row.proper; proper[i] = row.proper; sources[i] = inputs[i];
        if (cancelled()) return false;
        if (row.proper) {
          row.boundary_entries = atlas.boundary(anchor).genome.count;
          uint64_t nodes{};
          if (!checked_add(atlas.subtree_nodes(anchor.source_node()),1,nodes))
            return fail(err,errc::overflow,i,"automatic extraction size overflows");
          if (nodes > options_.max_search_nodes || atlas.subtree_leaves(anchor.source_node()) > options_.max_search_leaves)
            return fail(err,errc::resource_limit,i,"selected automatic clade exceeds search bounds");
          const load_options output{.memory=&extracted[i],.storage=options_.storage,.workers=1,
            .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
          started = clock_ns(); row.extracted = atlas.extract(anchor,fragments[i],output,row.extraction,err);
          row.extraction_ns = clock_ns()-started;
          if (!row.extracted || cancelled()) return false;
          auto validation = output;
          validation.root_boundary = {&fragments[i].genome_storage,fragments[i].nodes[0].genome};
          started = clock_ns(); row.validated = validate_semantics(fragments[i],validation,err,&row.validation);
          row.validation_ns = clock_ns()-started;
          if (!row.validated || cancelled()) return false;
          sources[i] = &fragments[i];
        } else if (inputs[i]->nodes.size() > options_.max_search_nodes || atlas.metrics().leaves > options_.max_search_leaves)
          return fail(err,errc::resource_limit,i,"automatic whole route exceeds search bounds");
        if (radii) {
          if (!selected_depth(*sources[i],controller,radii->depth[i],err)) return false;
          if (!checked_mul(radii->depth[i],2,radii->radius_bound[i]))
            return fail(err,errc::overflow,i,"selected radius bound overflows");
        }
      } // ALL selection/extraction/validation/depth precedes working or native adds.
      if (cancelled()) return false;
      buffer<radius_spr_candidate> candidates{controller,true}; buffer<radius_spr_rank> ranks{controller,true};
      buffer<radius_spr_report> epochs{controller,true};
      if (!rounds && !initialize_executor()) return false;
      all_collect_observation collection{report};
      feedback_step step{*sources[0],merger,controller,working,assigned,executor,candidates,epochs,ranks,
        nullptr,nullptr,reservation};
      step.all = &collection; step.fragment_sources = sources; step.automatic = &report; step.proper_sources = proper;
      step.weighted = ranked;
      step.shortlist = rounds && ranked && (rounds->operation.move_policy==automatic_move_policy::weighted_best ||
        rounds->operation.move_policy==automatic_move_policy::automatic_default ||
        rounds->operation.move_policy==automatic_move_policy::reference_weighted_best);
      step.baseline_last = rounds != nullptr;
      if (scan_lanes > 1) step.parallel = &parallel;
      if (evaluation_lanes>1) step.evaluation = &evaluation;
      if (phase_lanes > 1) step.verification = &verification;
      step.radii = radii;
      step.sampling_policy = rounds ? rounds->operation.sampling_policy : minimum_sampling_policy::local_edges;
      step.sampling_domain = rounds ? rounds->operation.sampling_domain : tree_sampling_domain::minimum_records;
      step.root_policy = rounds ? rounds->operation.root_policy : mutation_record_root_policy::include_ua;
      if (radii && radii->operation.refresh_whole) {
        step.refresh_trees = fragments; step.selected_sources = sources;
        step.selected_memory = extracted; step.refresh_memory = &refresh_memory;
      }
      if (query_enabled) {
        step.novelty_view = novelty_view;
        if (!weighted) step.novelty = &report.novelty;
        step.novelty_memory = query;
      }
      report.phase.start = start; report.phase.count = count; report.phase.radius = operation.radius; report.phase.pair_cap = cap;
      object_handle unused[4]{};
      const bool collected = spr_trees_impl(nullptr,report.sources,count,0,start,0,unused,
        nullptr,nullptr,nullptr,nullptr,err,&step,&report.phase);
      report.cancelled = report.cancelled || report.phase.cancelled; return collected;
    }();
  } // Runtime, working/query borrowers and extracted source graphs have retired.
  report.completed = succeeded; report.controller = spr_budget(controller);
  if (rounds) {
    rounds->initial_source = spr_budget(initial_source);
    for (size_t i = 0; i < count; ++i) rounds->initial_trees[i] = spr_budget(initial_memory[i]);
  }
  if (radii && radii->operation.refresh_whole) radii->refresh_source = spr_budget(refresh_memory);
  for (size_t i = 0; i < count; ++i) {
    report.extracted[i] = spr_budget(extracted[i]); report.working[i] = spr_budget(working[i]); report.assigned[i] = spr_budget(assigned[i]);
    if (query_enabled) {
      if (weighted) weighted->query[i] = spr_budget(query[i]); else report.novelty.query[i] = spr_budget(query[i]);
    }
  }
  return succeeded;
}

bool workspace::spr_trees_impl(const char* prefix, const object_handle* requested, size_t count,
                              uint64_t seed, uint64_t start, uint64_t trials,
                              object_handle (&outputs)[4], resident_spr_report* random,
                              resident_minimum_spr_report* minimum,
                              resident_minimum_best_spr_report* best,
                              resident_minimum_descent_spr_report* descent, error& err,
                              feedback_step* feedback, resident_collect_phase_report* collect,
                              resident_walk_phase_report* walk) noexcept {
  auto* checkpoints = feedback ? feedback->checkpoints : nullptr;
  auto* fanout = feedback ? feedback->fanout : nullptr;
  const bool parallel_fanout=fanout && fanout->materialization.lanes>1;
  const bool retained_packets=parallel_fanout&&fanout->materialization.packet_pairs;
  const bool commits_only=walk&&parallel_fanout;
  auto* all = feedback ? feedback->all : nullptr;
  auto* weighted = feedback ? feedback->weighted : nullptr;
  auto* radii = feedback ? feedback->radii : nullptr;
  // The ladder retains parallel/G/V observations even for ALL, whose replay
  // deliberately has no weighted recipe/evaluation behavior.
  auto* radius_details = radii ? &radii->last : weighted;
  const bool fragments = feedback && feedback->fragment_sources;
  auto report = walk ? spr_flow_observation{*walk} : collect ? spr_flow_observation{*collect} : descent ? spr_flow_observation{*descent}
                       : best ? spr_flow_observation{*best} : spr_flow_observation{*random};
  const bool radius_mode = best || descent || collect || walk;
  const bool indexed_walk = walk && !parallel_fanout && options_.radius_scoring == working_fitch_scoring::affected_ancestors;
  const bool indexed_fanout = fanout && !parallel_fanout && fanout->operation.scoring == working_fitch_scoring::affected_ancestors;
  const bool indexed_serial = indexed_walk || indexed_fanout || ((best || collect) &&
    !(feedback && feedback->parallel) && options_.radius_scoring == working_fitch_scoring::affected_ancestors);
  const bool minimum_mode = !fragments && (minimum || radius_mode);
  const auto minimum_observation = [&]() noexcept {
    if (walk) return spr_minimum_observation{*walk};
    if (collect) return spr_minimum_observation{*collect};
    if (descent) return spr_minimum_observation{*descent};
    if (best) return spr_minimum_observation{*best};
    return spr_minimum_observation{*minimum};
  };
  resident_sample_timer elapsed{report.total_ns};
  if (!valid_genome_access(options_.genome_access))
    return fail(err, errc::invalid_graph, 0, "invalid Fitch genome access policy");
  if (!valid_emission(options_.emission))
    return fail(err, errc::invalid_graph, 0, "invalid Fitch emission policy");
  if (radius_mode && !valid_radius_scoring(options_.radius_scoring))
    return fail(err,errc::invalid_graph,0,"invalid workspace radius scoring policy");
  if (fanout && !valid_radius_scoring(fanout->operation.scoring))
    return fail(err,errc::invalid_graph,0,"invalid endpoint fanout scoring policy");
  if (indexed_serial && !options_.score_bytes)
    return fail(err,errc::resource_limit,0,"cached radius scans need a positive SCORE limit");
  if ((!requested && !feedback) || !count || count > 4 || (!radius_mode && (!trials || trials > 8)))
    return fail(err, errc::resource_limit, 0, "resident SPR needs 1..4 sources and 1..8 valid trials each");
  uint64_t additional_slots = trials, journal_count{}, journal_bytes{}, epoch_count{}, rank_count{}, step_count{}, planned_edges{}, fanout_slots{};
  const uint64_t radius = walk ? walk->radius : collect ? collect->radius : descent ? descent->radius : best ? best->radius : 0;
  const uint64_t pair_cap = walk ? walk->pair_cap : collect ? collect->pair_cap : descent ? descent->pair_cap : best ? best->pair_cap : 0;
  const uint64_t max_epochs = descent ? descent->max_epochs : 1;
  const uint64_t max_moves = all ? pair_cap : collect ? collect->max_moves : fanout ? fanout->operation.max_moves : 1;
  const uint64_t max_steps = walk ? walk->max_steps : 1;
  const auto candidate_cap = parallel_fanout&&fanout->materialization.packet_pairs
    ?fanout->materialization.packet_pairs
    :fanout && fanout->operation.pair_cap > pair_cap ? fanout->operation.pair_cap : pair_cap;
  if (radius_mode) {
    if (!radius || !pair_cap || !max_epochs || !max_moves ||
        (!all && max_moves > (fanout ? radius_spr_rank_capacity : 4)) ||
        !max_steps || max_steps > (checkpoints ? 4 : final_walk_step_capacity))
      return fail(err, errc::resource_limit, 0, descent
        ? "SPR descent needs positive radius, pair cap and max epochs"
        : "radius SPR needs positive radius and pair cap");
    if(commits_only)additional_slots=1;
    if ((!commits_only&&!checked_add(pair_cap, collect ? max_moves : 1, additional_slots)) ||
        (weighted && !checked_add(additional_slots,weighted->operation.max_moves,additional_slots)) ||
        (radii && !checked_mul(additional_slots,radii->operation.max_stages,additional_slots)) ||
        !checked_mul(additional_slots, max_epochs, additional_slots) ||
        (walk && !checked_mul(additional_slots, max_steps, additional_slots)) ||
        (fanout && !commits_only && (!checked_add(fanout->operation.pair_cap, max_moves, fanout_slots) ||
                    !checked_add(additional_slots, fanout_slots, additional_slots))) ||
        !checked_mul(additional_slots, 4, planned_edges) ||
        !checked_mul(count, candidate_cap, journal_count) ||
        !checked_mul(journal_count, sizeof(radius_spr_candidate), journal_bytes) ||
        journal_count > __SIZE_MAX__ / sizeof(radius_spr_candidate) ||
        additional_slots > uint64_t(__INT64_MAX__) || planned_edges > uint64_t(__INT64_MAX__) ||
        additional_slots > __SIZE_MAX__ / (2 * sizeof(uint64_t)))
      return fail(err, errc::overflow, 0, "radius SPR all-pair journal/stable history plan overflows");
    if (descent && (!checked_mul(count, max_epochs, epoch_count) ||
        !checked_mul(epoch_count, sizeof(radius_spr_report), journal_bytes) ||
        epoch_count > __SIZE_MAX__ / sizeof(radius_spr_report)))
      return fail(err, errc::overflow, 0, "radius SPR epoch report plan overflows");
    if ((collect || fanout) && (!checked_mul(count, max_moves, rank_count) ||
        rank_count > __SIZE_MAX__ / sizeof(radius_spr_rank)))
      return fail(err, errc::overflow, 0, "radius SPR rank plan overflows");
    if (walk && (!checked_mul(count, max_steps, step_count) ||
        step_count > __SIZE_MAX__ / sizeof(radius_spr_walk_step)))
      return fail(err, errc::overflow, 0, "radius SPR walk step plan overflows");
  }
  if (!feedback && (!valid_name(prefix) || strlen(prefix) > 61))
    return fail(err, errc::malformed, 0, "invalid SPR prefix (identifier, at most 61 bytes)");
  char copied_prefix[62]{}; const auto prefix_size = feedback ? 0 : strlen(prefix);
  if (!feedback) memcpy(copied_prefix, prefix, prefix_size + 1);
  object_handle handles[4]{};
  for (size_t i = 0; i < count; ++i) {
    if (!feedback || fragments) handles[i] = requested[i];
    if (feedback && feedback->automatic && feedback->proper_sources[i]) handles[i] = {};
    report.jobs[i].source = handles[i];
  }
  uint64_t last_id{};
  if (!checked_add(start, count - 1, last_id))
    return fail(err, errc::overflow, 0, "SPR logical ID range overflows");
  if (!options_.workers || options_.workers > 64 || !options_.controller_bytes ||
      !options_.working_bytes || !options_.output_bytes || !options_.max_search_nodes ||
      !options_.max_search_leaves || (!radius_mode && !options_.attempts) || !options_.tile_sites)
    return fail(err, errc::resource_limit, 0, "invalid resident SPR worker/controller/working/output/search plan");

  char names[4][64]{}; uint32_t slots[4]{}; bool reserved_slots[16]{};
  const graph* sources[4]{};
  object_kind output_kinds[4]{};
  for (size_t i = 0; i < count; ++i) {
    report.jobs[i].id = start + i;
    if (checkpoints) checkpoints->final[i].id = start + i;
    if (!feedback) {
    memcpy(names[i], copied_prefix, prefix_size);
    names[i][prefix_size] = '_'; names[i][prefix_size + 1] = char('0' + i);
    names[i][prefix_size + 2] = 0;
    uint32_t available{};
    if (!graph_slot(names[i], available, err)) { err.offset = i; return false; }
    slots[i] = 16;
    for (uint32_t j = 0; j < 16; ++j)
      if (!objects_[j].occupied() && !reserved_slots[j] && detail::graph_generation_reusable(objects_[j].generation)) {
        slots[i] = j; reserved_slots[j] = true; break;
      }
    if (slots[i] == 16)
      return fail(err, errc::resource_limit, i, "insufficient free workspace graph slots for SPR batch");
    }
    sources[i] = fragments ? feedback->fragment_sources[i] : feedback ? &feedback->source : graph_view(handles[i], err);
    if (!sources[i]) { err.offset = i; return false; }
    const auto kind = fragments ? (feedback->fragment_sink(i) ? object_kind::anchored_fragment : object_kind::fitch_tree)
                               : feedback ? object_kind::merged_result : objects_[handles[i].slot].kind;
    if (minimum_mode && kind == object_kind::anchored_fragment)
      return fail(err, errc::unsupported, i, "minimum SPR requires an ordinary complete source, not an anchored fragment");
    if (!minimum_mode && kind != object_kind::sampled_tree && kind != object_kind::fitch_tree && kind != object_kind::anchored_fragment && kind != object_kind::imported_tree)
      return fail(err, errc::invalid_graph, i, "SPR requires independently owned sampled/Fitch trees or anchored fragments; sample a DAG first");
    // Each trajectory preserves its source's category, even in mixed/repeated
    // batches or when a fragment's actual fixed UA is the reference genome.
    output_kinds[i] = kind == object_kind::anchored_fragment ? object_kind::anchored_fragment : object_kind::fitch_tree;
    const auto& source = *sources[i];
    if (!source.finalized || source.root >= source.nodes.size() ||
        source.nodes.size() > options_.max_nodes || source.edges.size() > options_.max_edges ||
        (!minimum_mode && source.nodes.size() > options_.max_search_nodes))
      return fail(err, errc::resource_limit, i, "SPR whole input exceeds workspace graph/search bounds");
    if (!minimum_mode) {
      uint64_t leaves{};
      for (uint64_t j = 0; j < source.nodes.size(); ++j)
        if (source.nodes[j].kind == node_kind::leaf && ++leaves > options_.max_search_leaves)
          return fail(err, errc::resource_limit, i, "SPR whole input exceeds search leaf bound");
      uint64_t planned_slots{};
      if (!checked_add(source.nodes.size(), additional_slots, planned_slots) || planned_slots > uint64_t(__INT64_MAX__) ||
          planned_slots > __SIZE_MAX__ / (2 * sizeof(uint64_t)))
        return fail(err, errc::overflow, i, "SPR all-trial stable index plan overflows");
    }
  }
  workspace_snapshot snapshot{}; if (!list_objects(snapshot, err)) return false;
  uint64_t per_job{}, private_limits{}, reservation{};
  if (!checked_add(options_.working_bytes, options_.output_bytes, per_job) ||
      (indexed_serial && !checked_add(per_job,options_.score_bytes,per_job)) ||
      !checked_mul(count, per_job, private_limits) ||
      !checked_add(snapshot.reserved_bytes, options_.controller_bytes, reservation) ||
      !checked_add(reservation, private_limits, reservation))
    return fail(err, errc::overflow, 0, "resident SPR aggregate reservation overflow");
  report.reserved_bytes = reservation;
  if (feedback) report.reserved_bytes = reservation = feedback->reservation;
  if (reservation > options_.aggregate_bytes)
    return fail(err, errc::resource_limit, 0, "resident SPR controller/working/output limits exceed aggregate capacity");
  report.controller.limit_bytes = options_.controller_bytes;
  for (size_t i = 0; i < count; ++i) {
    report.jobs[i].working_budget.limit_bytes = options_.working_bytes;
    report.jobs[i].output_budget.limit_bytes = options_.output_bytes;
  }
  auto cancelled = [&]() noexcept {
    if (!options_.cancellation.stop_requested()) return false;
    report.cancelled = true;
    fail(err, errc::unsupported, 0, "resident SPR cancelled at a synchronous boundary; no outputs published");
    return true;
  };
  if (cancelled()) return false;

  memory_budget local_controller{options_.controller_bytes};
  auto& controller = feedback ? feedback->controller : local_controller;
  memory_budget local_working[4]{memory_budget{options_.working_bytes}, memory_budget{options_.working_bytes},
                                memory_budget{options_.working_bytes}, memory_budget{options_.working_bytes}};
  radius_score_rows scoring_rows{count,indexed_serial?options_.score_bytes:0};
  auto& working_memory = feedback ? feedback->working : local_working;
  memory_budget* output_memory[4]{}; working_tree* working[4]{};
  graph* projections[4]{}; graph* values[4]{}; graph* fanout_sources[4]{};
  retained_spr_job search_jobs[4]{};
  radius_spr_job best_jobs[4]{};
  radius_spr_descent_job descent_jobs[4]{};
  radius_spr_collect_job collect_jobs[4]{};
  radius_spr_walk_job walk_jobs[4]{};
  working_fitch_job publication_jobs[4]{};
  bool succeeded{};
  {
    // Native record spans are budgeted bounded controller storage, not hidden
    // worker-stack journals. They survive BOTH joined phases and report copies.
    buffer<retained_spr_trial> journal{controller, true};
    buffer<radius_spr_candidate> local_candidates{controller, true};
    buffer<radius_spr_report> local_epochs{controller, true};
    buffer<radius_spr_rank> local_ranks{controller, true};
    buffer<radius_spr_walk_step> local_steps{controller, true};
    evaluation_wave_group fanout_bank{controller,fanout ? fanout->materialization : fanout_materialization_options{},
      parallel_fanout ? &fanout->materialization_waves : nullptr};
    auto& candidates = feedback ? feedback->candidates : local_candidates;
    auto& epochs = feedback ? feedback->epochs : local_epochs;
    auto& ranks = feedback ? feedback->ranks : local_ranks;
    auto& steps = feedback && feedback->walk_steps ? *feedback->walk_steps : local_steps;
    succeeded = [&]() noexcept {
      sampling_batch_options batch_options{.memory=&controller, .workers=options_.workers,
        .aggregate_owned_bytes=options_.aggregate_bytes, .cancellation=options_.cancellation};
      sampling_executor local_executor{};
      auto& executor = feedback ? feedback->executor : local_executor;
      const auto initialize_working = [&](const sampled_tree_view* views) noexcept {
        for (size_t i = 0; i < count; ++i) {
          if (cancelled()) return false;
          const auto job_started = clock_ns();
          const bool initialized = [&]() noexcept {
            void* allocation{};
            if (feedback) output_memory[i] = &feedback->assigned[i];
            else {
              allocation = memory_->allocate(sizeof(memory_budget), err);
              if (!allocation) return false;
              output_memory[i] = ::new (allocation) memory_budget{options_.output_bytes};
            }
            allocation = memory_->allocate(sizeof(working_tree), err); if (!allocation) return false;
            working[i] = ::new (allocation) working_tree{};
            load_options options{.memory=&working_memory[i], .storage=options_.storage, .workers=1,
              .max_nodes=options_.max_nodes, .max_edges=options_.max_edges,
              .root_boundary={&sources[i]->genome_storage, sources[i]->nodes[sources[i]->root].genome}};
            const bool ready = views ? working[i]->initialize(views[i], options, err, {additional_slots})
                                     : working[i]->initialize(*sources[i], options, err, {additional_slots});
            if (!ready) return false;
            report.jobs[i].initialized = true;
            if (radii) { ++radii->working_initializations[i]; radii->working_ready[i] = true; }
            options.memory = output_memory[i];
            fitch_options algorithm{options_.tile_sites, options_.max_active_sites, options_.max_node_site_work};
            algorithm.genome_access = options_.genome_access;
            algorithm.emission = options_.emission;
            algorithm.max_journal_entries = options_.max_journal_entries;
            if (walk) {
              auto& job = walk_jobs[i];
              job.id = start + i; job.working = working[i]; job.memory = scoring_rows.scratch(i,output_memory[i],indexed_walk);
              job.options = options; job.options.memory = job.memory; job.algorithm = algorithm;
              if(retained_packets)job.options.root_boundary=working[i]->boundary();
              job.operation = walk->operation;
              job.scoring = options_.radius_scoring;
              if (checkpoints) { job.operation.max_steps = 1; job.continuation.enabled = true; }
              job.leaf_access = working_fitch_leaf_access::stream;
              job.candidates = candidates.data() + i * size_t(candidate_cap);
              job.candidate_capacity = size_t(candidate_cap);
              job.steps = steps.data() + i * size_t(max_steps); job.step_capacity = size_t(max_steps);
            } else if (collect) {
              auto& job = collect_jobs[i];
              job.id = start + i; job.working = working[i]; job.memory = scoring_rows.scratch(i,output_memory[i]);
              job.options = options; job.options.memory = job.memory; job.algorithm = algorithm;
              job.operation = {radius, pair_cap, all ? 0 : max_moves, feedback->acceptance,
                all ? radius_spr_collect_mode::all_profitable : radius_spr_collect_mode::ranked,options_.radius_scoring};
              job.leaf_access = working_fitch_leaf_access::stream;
              job.candidates = candidates.data() + i * size_t(pair_cap);
              job.candidate_capacity = size_t(pair_cap);
              job.ranks = ranks.data() + i * size_t(max_moves);
              job.rank_capacity = size_t(max_moves);
            } else if (descent) {
              auto& job = descent_jobs[i];
              job.id = start + i; job.working = working[i]; job.memory = output_memory[i];
              job.options = options; job.algorithm = algorithm;
              job.operation = {radius, pair_cap, max_epochs};
              job.leaf_access = working_fitch_leaf_access::stream;
              job.candidates = candidates.data() + i * size_t(pair_cap);
              job.candidate_capacity = size_t(pair_cap);
              job.epochs = epochs.data() + i * size_t(max_epochs);
              job.epoch_capacity = size_t(max_epochs);
            } else if (best) {
              auto& job = best_jobs[i];
              job.id = start + i; job.working = working[i]; job.memory = scoring_rows.scratch(i,output_memory[i]);
              job.options = options; job.options.memory = job.memory; job.algorithm = algorithm;
              job.operation = {best->radius, best->pair_cap,options_.radius_scoring};
              job.leaf_access = working_fitch_leaf_access::stream;
              job.candidates = candidates.data() + i * size_t(best->pair_cap);
              job.candidate_capacity = size_t(best->pair_cap);
            } else {
              auto& job = search_jobs[i];
              job.id = start + i; job.working = working[i]; job.memory = output_memory[i];
              job.options = options; job.algorithm = algorithm;
              job.operation = {.trials=trials, .seed=seed, .attempts=options_.attempts};
              job.mode = retained_spr_mode::direct;
              job.leaf_access = working_fitch_leaf_access::stream;
              job.trials = journal.data() + i * size_t(trials);
              job.trial_capacity = size_t(trials);
            }
            return true;
          }();
          report.jobs[i].prepare_ns = clock_ns() - job_started;
          if (!initialized) {
            auto& observed = report.jobs[i]; observed.status = sampling_job_status::failed;
            observed.problem = err.code; observed.problem_offset = err.offset;
            return false;
          }
        }
        return true;
      };
      const auto prepare_start = clock_ns();
      const bool prepared = [&]() noexcept {
        if (radius_mode) {
          if (!candidates.resize(size_t(journal_count), err)) return false;
          if (descent && !epochs.resize(size_t(epoch_count), err)) return false;
          if ((collect || fanout) && !ranks.resize(size_t(rank_count), err)) return false;
          if (walk && !steps.resize(size_t(step_count), err)) return false;
        } else if (!journal.resize(count * size_t(trials), err)) return false;
        if (!minimum_mode) return initialize_working(nullptr);
        auto observed_minimum = minimum_observation();

        // These are LOCAL borrowed selections, never workspace graph owners.
        // The sampler dies before its plan; views/records die before search.
        // Each working initializer copies its topology and keeps only source.
        minimum_mutation_plan plan{};
        tree_sampler sampler{};
        sampled_tree_view views[4]{};
        sampling_job samples[4]{};
        const auto& source = *sources[0];
        load_options prepare_options{.memory=&controller, .storage=options_.storage, .workers=1,
          .max_nodes=options_.max_nodes, .max_edges=options_.max_edges,
          .root_boundary={&source.genome_storage, source.nodes[source.root].genome}};
        const auto source_started = clock_ns();
        const auto sampling_policy = feedback ? feedback->sampling_policy : minimum_sampling_policy::local_edges;
        const auto root_policy = feedback ? feedback->root_policy : mutation_record_root_policy::include_ua;
        const bool source_ready = plan.initialize(source, prepare_options, root_policy, sampling_policy, observed_minimum.preparation,
          err, options_.cancellation) && sampler.initialize(plan, err);
        observed_minimum.source_prepare_ns = clock_ns() - source_started;
        report.cancelled = observed_minimum.preparation.cancelled;
        if (!source_ready || cancelled()) return false;
        const bool runtime_ready = feedback || executor.initialize(count, batch_options, err);
        report.runtime = executor.metrics();
        if (!runtime_ready || cancelled()) return false;
        for (size_t i = 0; i < count; ++i) {
          samples[i].id = start + i; samples[i].view = views + i;
          samples[i].mode = sampling_output_mode::source_view;
          samples[i].options = prepare_options; samples[i].options.memory = &working_memory[i];
        }
        observed_minimum.native_source_current_bytes = source.memory->current();
        observed_minimum.native_controller_current_bytes = controller.current();
        const auto sampling_started = clock_ns();
        const bool selected = executor.run(sampler, observed_minimum.sample_seed, samples, count, observed_minimum.sampling, err);
        observed_minimum.sampling_ns = clock_ns() - sampling_started;
        for (size_t i = 0; i < count; ++i) {
          auto& observed = observed_minimum.views[i]; const auto& sample = samples[i];
          observed.status = sample.status; observed.problem = sample.problem.code;
          observed.problem_offset = sample.problem.offset; observed.selection = sample.sampling;
          observed.validation = sample.validation; observed.retained_bytes = working_memory[i].current();
        }
        report.cancelled = report.cancelled || observed_minimum.sampling.cancelled != 0;
        if (!selected || cancelled()) return false;
        // ALL selections must pass search caps before ANY working owner starts.
        // Alternatives can make source N larger than every selected tree.
        for (size_t i = 0; i < count; ++i) {
          auto failed_selection = [&](errc code, const char* message) noexcept {
            fail(err, code, i, message);
            auto& observed = report.jobs[i]; observed.status = sampling_job_status::failed;
            observed.problem = err.code; observed.problem_offset = err.offset; return false;
          };
          if (views[i].node_count() > options_.max_search_nodes)
            return failed_selection(errc::resource_limit, "minimum SPR selected tree exceeds search node bound");
          uint64_t leaves{};
          for (uint64_t j = 0; j < views[i].node_count(); ++j)
            if (views[i].node_payload(j).kind == node_kind::leaf && ++leaves > options_.max_search_leaves)
              return failed_selection(errc::resource_limit, "minimum SPR selected tree exceeds search leaf bound");
          uint64_t planned_slots{};
          if (!checked_add(views[i].node_count(), additional_slots, planned_slots) ||
              planned_slots > uint64_t(__INT64_MAX__) || planned_slots > __SIZE_MAX__ / (2 * sizeof(uint64_t)))
            return failed_selection(errc::overflow, "minimum SPR all-trial stable index plan overflows");
          if (radius_mode) {
            uint64_t edge_slots{};
            if (!checked_add(views[i].edge_count(), planned_edges, edge_slots) || edge_slots > uint64_t(__INT64_MAX__))
              return failed_selection(errc::overflow, "radius SPR all-pair edge history plan overflows");
          }
        }
        return initialize_working(views);
      }();
      report.prepare_ns = clock_ns() - prepare_start;
      if (!prepared || cancelled()) return false;

      if (!minimum_mode) {
        const bool ready = feedback || executor.initialize(count, batch_options, err);
        report.runtime = executor.metrics();
        if (!ready || cancelled()) return false;
        if (fragments) {
          collect->native_source_current_bytes = feedback->source_current(count);
          collect->native_controller_current_bytes = controller.current();
        }
      }
      // One concrete assignment phase serves old public outputs and private
      // feedback baselines/endpoints. Packed endpoint jobs retain row IDs.
      const auto assign = [&](bool baseline) noexcept {
        const bool rank_assignment = feedback && feedback->collecting();
        size_t rows[4]{}, assigned_count{};
        for (size_t i = 0; i < count; ++i) {
          if (radii && feedback->active_rows && !feedback->active_rows[i]) continue;
          if (feedback && !baseline && (rank_assignment
              ? !feedback->rank_report().jobs[i].eligible : checkpoints
              ? !checkpoints->level[feedback->rank].jobs[i].eligible
              : walk ? !walk_jobs[i].report.accepted_steps
                     : !descent_jobs[i].report.committed_epochs)) continue;
          rows[assigned_count] = i;
          const auto allocation_failed = [&]() noexcept {
            if (!(fanout && rank_assignment)) {
              auto& observed = report.jobs[i]; observed.status = sampling_job_status::failed;
              observed.problem = err.code; observed.problem_offset = err.offset;
            }
            if (feedback) {
              auto& record = feedback->assignment(baseline, i);
              record.status = sampling_job_status::failed; record.problem = err.code; record.problem_offset = err.offset;
              if (rank_assignment && !baseline) {
                auto& rank_job = feedback->rank_report().jobs[i];
                rank_job.problem = err.code; rank_job.problem_offset = err.offset;
              }
            }
            return false;
          };
          auto* allocation = memory_->allocate(sizeof(graph), err);
          if (!allocation) return allocation_failed();
          projections[i] = ::new (allocation) graph{};
          allocation = memory_->allocate(sizeof(graph), err);
          if (!allocation) return allocation_failed();
          values[i] = ::new (allocation) graph{};
          auto& job = publication_jobs[assigned_count++];
          job = {};
          job.id = start + i; job.input = working[i]; job.memory = output_memory[i];
          job.options = walk ? walk_jobs[i].options : collect ? collect_jobs[i].options : descent ? descent_jobs[i].options : best ? best_jobs[i].options : search_jobs[i].options;
          job.options.memory = job.memory; // Assignment always owns ASSIGNED, never scan SCORE.
          job.algorithm = walk ? walk_jobs[i].algorithm : collect ? collect_jobs[i].algorithm : descent ? descent_jobs[i].algorithm : best ? best_jobs[i].algorithm : search_jobs[i].algorithm;
          job.mode = working_fitch_mode::compact_snapshot; job.leaf_access = working_fitch_leaf_access::point;
          job.projection = projections[i]; job.output = values[i];
        }
        // Zero eligible endpoints is a genuine skipped phase, not count0 work.
        if (!assigned_count) return true;
        if (cancelled()) return false;
        if (minimum_mode || fragments) {
          auto observed_minimum = minimum_observation();
          if (baseline) {
            feedback->baseline_source_current() = feedback->source_current(count);
            feedback->baseline_controller_current() = controller.current();
          } else {
            const auto source_current = feedback ? feedback->source_current(count) : sources[0]->memory->current();
            const auto controller_current = controller.current();
            if (!(fanout && rank_assignment)) {
              observed_minimum.publication_source_current_bytes = source_current;
              observed_minimum.publication_controller_current_bytes = controller_current;
            }
            if (checkpoints && !rank_assignment) {
              auto& level = checkpoints->level[feedback->rank];
              level.assignment_source_current_bytes = observed_minimum.publication_source_current_bytes;
              level.assignment_controller_current_bytes = observed_minimum.publication_controller_current_bytes;
            }
            if (rank_assignment) {
              auto& rank = feedback->rank_report();
              rank.source_current_bytes = source_current;
              rank.controller_current_bytes = controller_current;
            }
          }
        }
        if (feedback) for (size_t j = 0; j < assigned_count; ++j) {
          auto& record = feedback->assignment(baseline, rows[j]);
          record.attempted = true;
        }
        auto& batch = baseline ? feedback->baseline_batch()
                    : rank_assignment ? feedback->rank_report().batch
                    : checkpoints ? checkpoints->level[feedback->rank].assignment : report.publication;
        const bool assigned = executor.run_working_fitch(publication_jobs, assigned_count, batch, err);
        if ((collect || checkpoints) && !baseline && !(fanout && rank_assignment)) report.publication = batch;
        for (size_t j = 0; j < assigned_count; ++j) {
          const auto i = rows[j]; const auto& job = publication_jobs[j];
          if (!baseline && !(fanout && rank_assignment)) {
            auto& observed = report.jobs[i];
            observed.status = observed.publication_status = job.status;
            observed.problem = job.problem.code; observed.problem_offset = job.problem.offset;
            observed.compact = job.compact; observed.reassignment = job.reassignment; observed.validation = job.validation;
            observed.publication_ns = job.total_ns;
          }
          if (feedback) {
            auto& record = feedback->assignment(baseline, i);
            record.status = job.status; record.problem = job.problem.code; record.problem_offset = job.problem.offset;
            record.verified = job.status == sampling_job_status::succeeded;
            record.score = job.score; record.ua_score = job.ua_score;
            record.compact_mutations = job.compact.mutations; record.assignment_ns = job.total_ns;
            if (rank_assignment && !baseline) {
              auto& rank_job = feedback->rank_report().jobs[i];
              rank_job.problem = job.problem.code; rank_job.problem_offset = job.problem.offset;
            }
            if (values[i]->finalized) {
              record.nodes = values[i]->nodes.size(); record.edges = values[i]->edges.size();
              record.mutations = values[i]->mutations.size(); record.alleles = values[i]->alleles.size();
            }
          }
        }
        report.cancelled = report.cancelled || batch.cancelled != 0;
        if (!assigned || cancelled()) return false;
        if (baseline && fragments) for (size_t j = 0; j < assigned_count; ++j) {
          const auto i = rows[j];
          const auto& raw = feedback->control_score(i);
          const auto& actual = publication_jobs[j];
          if (actual.score != raw.score || actual.ua_score != raw.ua_score) {
            auto& observed = report.jobs[i]; observed.status = sampling_job_status::failed;
            observed.problem = errc::invalid_graph; observed.problem_offset = i;
            auto& record = feedback->assignment(true,i); record.verified = false;
            record.problem = errc::invalid_graph; record.problem_offset = i;
            return fail(err,errc::invalid_graph,i,"assigned fragment baseline disagrees with raw fixed-UA optimum");
          }
        }
        if (!baseline) for (size_t j = 0; j < assigned_count; ++j) {
          const auto i = rows[j]; const auto& job = publication_jobs[j];
          const auto* selected = rank_assignment ? &feedback->rank_report().jobs[i].selected : nullptr;
          if (job.score != (selected ? selected->score : walk ? walk_jobs[i].report.score : descent ? descent_jobs[i].report.score : best ? best_jobs[i].report.score : search_jobs[i].final_score) ||
              job.ua_score != (selected ? selected->ua_score : walk ? walk_jobs[i].report.ua_score : descent ? descent_jobs[i].report.ua_score : best ? best_jobs[i].report.ua_score : search_jobs[i].final_ua_score)) {
            if (!(fanout && rank_assignment)) {
              auto& observed = report.jobs[i]; observed.status = sampling_job_status::failed;
              observed.problem = errc::invalid_graph; observed.problem_offset = i;
            }
            if (feedback) {
              auto& record = feedback->assignment(false, i);
              record.verified = false; record.problem = errc::invalid_graph; record.problem_offset = i;
              if (rank_assignment) {
                auto& rank_job = feedback->rank_report().jobs[i];
                rank_job.problem = errc::invalid_graph; rank_job.problem_offset = i;
              }
            }
            return fail(err, errc::invalid_graph, i, "assigned SPR output disagrees with retained fixed-UA optimum");
          }
        }
        return !feedback || !cancelled();
      };
      const auto ingest = [&](bool baseline) noexcept {
        if (parallel_fanout && !feedback->ranking)
          for (auto& job:publication_jobs) job={}; // Verified OUTPUT owns its payload.
        // ALL verified and ALL rank tokens resolved before irreversible ordered
        // PRIVATE ingestion. Owned outputs outlive their projection queries.
        for (size_t i = 0; i < count; ++i) {
          if (!values[i]) continue;
          if (baseline && !feedback->emit_walk_baseline) {
            // The verified baseline remains a score barrier, not a public
            // occurrence. End both borrows before reusing ASSIGNED for a move.
            values[i]->~graph(); memory_->deallocate(values[i]); values[i] = nullptr;
            projections[i]->~graph(); memory_->deallocate(projections[i]); projections[i] = nullptr;
            continue;
          }
          if (!baseline && feedback->novelty && !feedback->novelty->last[i].admitted) {
            // All trials are resolved; retire borrowers before budget reuse.
            values[i]->~graph(); memory_->deallocate(values[i]); values[i] = nullptr;
            projections[i]->~graph(); memory_->deallocate(projections[i]); projections[i] = nullptr;
            continue;
          }
          auto& record = feedback->assignment(baseline, i);
          if (cancelled()) return false;
          record.add_attempted = true; const auto started = clock_ns();
          if (radii) { ++radii->public_add_attempts; ++radii->stages[feedback->radius_stage].public_add_attempts; }
          record.added = fragments && feedback->fragment_sink(i) ? feedback->merger.add_fragment_contexts(*values[i], err)
                                   : feedback->merger.add(*values[i], err);
          record.add_ns = clock_ns() - started;
          if (!record.added) { record.problem = err.code; record.problem_offset = err.offset; return false; }
          feedback->added(baseline, i);
          if (parallel_fanout && !feedback->ranking&&!retained_packets) {
            fanout_sources[i]=values[i]; values[i]=nullptr;
          } else {
            values[i]->~graph(); memory_->deallocate(values[i]); values[i] = nullptr;
          }
          projections[i]->~graph(); memory_->deallocate(projections[i]); projections[i] = nullptr;
        }
        // Deferred records have drained; clear pointers before budget reuse.
        for (auto& job : publication_jobs) job = {};
        return !cancelled();
      };
      bool stage_has_candidates{};
      const auto materialize_import_waves = [&](bool selected) noexcept {
        auto& waves=selected ? weighted->selected_waves : radius_details->evaluation_waves;
        uint64_t available{},ordinal{}; size_t next_row{};
        for (size_t row=0;row<count;++row) {
          const auto length=selected ? weighted->selected_count[row] : collect_jobs[row].report.ranked_moves;
          if ((!radii || feedback->active_rows[row]) && length>available) available=length;
        }
        while (ordinal<available) {
          evaluation_wave_recipe recipes[4]{}; size_t size{};
          // Preserve each import policy's B1 ordinal/row stream, including
          // ragged rows, while filling the same bank across ordinal tails.
          while (ordinal<available && size<size_t(radius_details->operation.evaluation_lanes)) {
            if (next_row==count) { next_row=0; ++ordinal; continue; }
            const auto row=next_row++; const auto& native=collect_jobs[row].report;
            const auto length=selected ? weighted->selected_count[row] : native.ranked_moves;
            if ((radii && !feedback->active_rows[row]) || ordinal>=length) continue;
            recipes[size++]={sources[row],collect_jobs[row].options,collect_jobs[row].algorithm,
              selected ? weighted->selected[row][size_t(ordinal)].move : collect_jobs[row].ranks[size_t(ordinal)],row,start+row,
              radii ? radii->source_generation[row] : 0,ordinal,native.pairs,selected ? length : 0};
          }
          if (!size) continue;
          if (!selected) stage_has_candidates=true;
          if (cancelled()) return false;
          ++all->replay_batches_attempted;
          struct wave_cleanup {
            evaluation_wave_group& owner;
            ~wave_cleanup() { owner.retire(); }
          } cleanup{*feedback->evaluation};
          const bool generated=feedback->evaluation->run(executor,recipes,size,radii ? feedback->radius_stage : 0,err,selected ? &waves : nullptr);
          report.publication=waves.last_batch;
          report.cancelled=report.cancelled || waves.last_batch.cancelled!=0;
          const auto observe = [&](size_t i) noexcept {
            const auto& lane=waves.last[i]; const auto row=size_t(lane.row);
            waves.last_row=lane.row; waves.last_source_id=lane.source_id; waves.last_generation=lane.generation;
            feedback->rank=size_t(lane.rank);
            // A physical packet can cross ordinals or split one ordinal.
            // Logical LAST retains exactly the latest ordinal's row prefix.
            if (!all->last.eligible || all->last.rank!=lane.rank) all->last={};
            auto& last=all->last; last.rank=lane.rank;
            if (!last.jobs[row].eligible) ++last.eligible;
            last.jobs[row]=lane.replay;
            last.source_current_bytes=feedback->source_current(count);
            last.controller_current_bytes=controller.current();
            auto& observed=report.jobs[row];
            if (lane.initialized) {
              const auto& job=feedback->evaluation->job(i);
              observed.status=observed.publication_status=job.status;
              observed.compact=job.compact; observed.reassignment=job.reassignment; observed.validation=job.validation;
              observed.publication_ns=job.total_ns;
            }
            if (!lane.initialized || (lane.replay.problem!=errc::none &&
                observed.publication_status==sampling_job_status::pending))
              observed.status=observed.publication_status=sampling_job_status::failed;
            observed.problem=lane.replay.problem; observed.problem_offset=lane.replay.problem_offset;
          };
          if (!generated) {
            size_t failed{};
            while (failed<size && waves.last[failed].replay.problem==errc::none) ++failed;
            if (failed==size) {
              failed=0;
              while (failed+1<size && waves.last[failed].replay.assignment.verified) ++failed;
            }
            for (size_t i=0;i<=failed;++i) observe(i);
            // A generation-failed wave imports nothing, including successful
            // siblings; earlier completed waves remain in the retained owner.
            return false;
          }
          ++all->replay_batches_verified;
          bool proper[4]{};
          for (size_t i=0;i<size;++i)
            proper[i]=fragments && feedback->fragment_sink(size_t(recipes[i].row));
          const bool prepared=feedback->evaluation->prepare(executor,recipes,proper,size,err);
          report.cancelled=report.cancelled || waves.last_preparation_batch.cancelled!=0;
          if (!prepared) {
            size_t failed{};
            while (failed<size && waves.last[failed].preparation_status!=merge_preparation_status::failed) ++failed;
            if (failed==size) {
              failed=0;
              while (failed+1<size && waves.last[failed].preparation_status==merge_preparation_status::succeeded) ++failed;
            }
            auto& lane=waves.last[failed];
            lane.replay.problem=lane.preparation.problem!=errc::none ? lane.preparation.problem : err.code;
            lane.replay.problem_offset=lane.preparation.problem!=errc::none ? lane.preparation.problem_offset : err.offset;
            for (size_t i=0;i<=failed;++i) observe(i);
            // Every preparation job has drained. No successful sibling of a
            // failed packet imports; the retained earlier prefix stays usable.
            return false;
          }
          for (size_t i=0;i<size;++i) {
            observe(i);
            if (cancelled()) return false;
            const auto row=size_t(waves.last[i].row);
            auto& replay=all->last.jobs[row]; auto& record=replay.assignment;
            record.add_attempted=true;
            if (radii) { ++radii->public_add_attempts; ++radii->stages[feedback->radius_stage].public_add_attempts; }
            const auto started=clock_ns(); const auto& input=feedback->evaluation->preparation(i);
            auto& lane=waves.last[i];
            record.added=proper[i]
              ? feedback->merger.add_fragment_prepared_contexts(input,lane.prepared_fragment,err)
              : feedback->merger.add_prepared(input,lane.prepared_add,err);
            record.add_ns=clock_ns()-started;
            if (!record.added) {
              replay.problem=record.problem=err.code; replay.problem_offset=record.problem_offset=err.offset;
              waves.last[i].replay=replay;
              return false;
            }
            waves.last[i].replay=replay; feedback->added(false,row);
          }
          if (cancelled()) return false;
          ++all->replay_batches_completed; ++waves.completed;
        }
        return !cancelled();
      };
      const auto evaluate_waves = [&]() noexcept {
        auto& waves=weighted->evaluation_waves;
        size_t next_row{};
        uint64_t cursor{};
        while (next_row<count) {
          evaluation_wave_recipe recipes[4]{}; size_t size{};
          while (next_row<count && size<size_t(weighted->operation.evaluation_lanes)) {
            const auto row=next_row;
            const auto& native=collect_jobs[row].report;
            const auto available=weighted->shortlist_applied ? weighted->shortlisted_candidates[row] : native.pairs;
            if ((radii && !feedback->active_rows[row]) || cursor>=available) {
              ++next_row; cursor=0; continue;
            }
            const auto rank=cursor++; radius_spr_rank move{};
            if (weighted->shortlist_applied) {
              move=collect_jobs[row].ranks[size_t(rank)];
            } else {
              const auto& candidate=collect_jobs[row].candidates[size_t(rank)];
              if (!candidate.scored || !weighted_domain(native.baseline_score,candidate.score,weighted->operation)) continue;
              move={rank,candidate.src,candidate.dst,candidate.lca,candidate.score,candidate.ua_score};
            }
            recipes[size++]={sources[row],collect_jobs[row].options,collect_jobs[row].algorithm,
              move,row,start+row,radii ? radii->source_generation[row] : 0,rank,native.pairs};
          }
          if (!size) continue;
          // The App158 refresh witness precedes assignment and cost filtering.
          stage_has_candidates=true;
          if (cancelled()) return false;
          weighted->evaluation_last={}; for (auto& term:weighted->cost_last) term={};
          ++weighted->evaluation_batches_attempted;
          struct wave_cleanup {
            evaluation_wave_group& owner;
            ~wave_cleanup() { owner.retire(); }
          } cleanup{*feedback->evaluation};
          const bool generated=feedback->evaluation->run(executor,recipes,size,radii ? feedback->radius_stage : 0,err);
          report.publication=waves.last_batch;
          report.cancelled=report.cancelled || waves.last_batch.cancelled!=0;
          const auto observe = [&](size_t i) noexcept {
            const auto& lane=waves.last[i]; const auto& job=feedback->evaluation->job(i);
            const auto row=size_t(lane.row);
            waves.last_row=lane.row; waves.last_source_id=lane.source_id; waves.last_generation=lane.generation;
            feedback->rank=size_t(lane.rank);
            weighted->evaluation_last={}; auto& last=weighted->evaluation_last;
            last.rank=feedback->rank; last.eligible=1; last.jobs[row]=lane.replay;
            last.source_current_bytes=feedback->source_current(count);
            last.controller_current_bytes=controller.current();
            // Physical batch facts belong to waves, not a fake source row.
            auto& observed=report.jobs[row]; observed.status=observed.publication_status=job.status;
            observed.problem=lane.replay.problem; observed.problem_offset=lane.replay.problem_offset;
            observed.compact=job.compact; observed.reassignment=job.reassignment; observed.validation=job.validation;
            observed.publication_ns=job.total_ns;
          };
          if (!generated) {
            size_t failed{};
            while (failed+1<size && waves.last[failed].replay.problem==errc::none) ++failed;
            if (waves.last[failed].initialized) observe(failed);
            else {
              const auto& lane=waves.last[failed]; const auto row=size_t(lane.row);
              waves.last_row=lane.row; waves.last_source_id=lane.source_id; waves.last_generation=lane.generation;
              weighted->evaluation_last={}; auto& last=weighted->evaluation_last;
              last.rank=lane.rank;
              last.eligible=1; last.jobs[row]=waves.last[failed].replay;
              report.jobs[row].status=report.jobs[row].publication_status=sampling_job_status::failed;
              report.jobs[row].problem=err.code; report.jobs[row].problem_offset=err.offset;
            }
            return false;
          }
          ++weighted->evaluation_batches_verified;
          if (cancelled()) return false;
          for (size_t i=0;i<size;++i) {
            observe(i); auto& lane=waves.last[i]; auto& term=lane.term;
            const auto row=size_t(lane.row); const auto& native=collect_jobs[row].report;
            term.attempted=true;
            const auto failed = [&]() noexcept {
              auto& last=weighted->evaluation_last.jobs[row];
              last.problem=last.assignment.problem=lane.replay.problem=lane.replay.assignment.problem=err.code;
              last.problem_offset=last.assignment.problem_offset=lane.replay.problem_offset=
                lane.replay.assignment.problem_offset=err.offset;
              weighted->cost_last[row]=term;
              report.jobs[row].problem=err.code; report.jobs[row].problem_offset=err.offset;
              return false;
            };
            if (cancelled()) return failed();
            ++weighted->queries; ++waves.queries;
            if (!feedback->merger.count_novel_tree_partitions(feedback->novelty_view,feedback->evaluation->output(i),
                  feedback->novelty_memory[row],term.query,err)) return failed();
            if (weighted->operation.cost_policy==weighted_cost_policy::reference_nodes && term.query.unknown_leaves) {
              fail(err,errc::invalid_graph,row,"reference node scoring requires the retained named universe"); return failed();
            }
            if (!weighted_collect_detail::cost(native.baseline_score,recipes[i].move.score,term.query.novel_partitions,
                  weighted->operation.parsimony_coefficient,weighted_node_coefficient(weighted->operation),
                  term.parsimony_delta,term.cost,err)) { err.offset=row; return failed(); }
            term.complete=true; term.negative=term.cost<0; weighted->cost_last[row]=term;
            ++weighted->evaluated[row]; ++waves.evaluated;
            if (term.negative) ++weighted->negative[row];
            if (!weighted_admitted(term.cost,weighted->operation)) continue;
            const resident_weighted_recipe recipe{recipes[i].move,term.parsimony_delta,term.cost,term.query.novel_partitions};
            if(!retain_weighted_recipe(weighted->selected[row],weighted->operation.max_moves,
                 weighted->selected_count[row],recipe,row,err))return failed();
          }
          ++weighted->evaluation_batches_completed; ++waves.completed;
        }
        return !cancelled();
      };
      const auto evaluate_native_costs = [&]() noexcept {
        // Native scans and independent baseline TOTAL/UA controls succeeded
        // before this pass. Only selected outputs need a fresh assignment.
        weighted->evaluation_last={};
        for (auto& term:weighted->cost_last) term={};
        for (size_t row=0;row<count;++row) {
          if (radii && !feedback->active_rows[row]) continue;
          const auto& native=collect_jobs[row].report;
          const auto available=weighted->shortlist_applied ? weighted->shortlisted_candidates[row] : native.pairs;
          for (uint64_t rank=0;rank<available;++rank) {
            radius_spr_rank recipe{};
            if (weighted->shortlist_applied) recipe=collect_jobs[row].ranks[size_t(rank)];
            else {
              const auto& candidate=collect_jobs[row].candidates[size_t(rank)];
              if (!candidate.scored || !weighted_domain(native.baseline_score,candidate.score,weighted->operation)) continue;
              recipe={rank,candidate.src,candidate.dst,candidate.lca,candidate.score,candidate.ua_score};
            }
            stage_has_candidates=true;
            if (cancelled()) return false;
            ++weighted->native_cost_attempted;
            auto& last=weighted->native_cost_last; last={};
            last.row=row; last.source_id=start+row; last.stage=radii ? feedback->radius_stage : 0;
            last.generation=radii ? radii->source_generation[row] : 0;
            last.rank=rank; last.native_pairs=native.pairs;
            last.baseline_score=native.baseline_score; last.baseline_ua_score=native.baseline_ua_score; last.recipe=recipe;
            auto& term=last.term; term.attempted=true;
            if (!weighted_collect_detail::cost(native.baseline_score,recipe.score,0,
                  weighted->operation.parsimony_coefficient,0,term.parsimony_delta,term.cost,err)) {
              err.offset=row; last.problem=err.code; last.problem_offset=err.offset;
              weighted->cost_last[row]=term; report.jobs[row].problem=err.code; report.jobs[row].problem_offset=err.offset;
              return false;
            }
            term.complete=true; term.negative=term.cost<0; weighted->cost_last[row]=term;
            ++weighted->native_cost_completed; ++weighted->evaluated[row];
            if (term.negative) ++weighted->negative[row];
            if (!weighted_admitted(term.cost,weighted->operation)) continue;
            const resident_weighted_recipe selected{recipe,term.parsimony_delta,term.cost,0};
            if(!retain_weighted_recipe(weighted->selected[row],weighted->operation.max_moves,
                 weighted->selected_count[row],selected,row,err)) {
              last.problem=err.code;last.problem_offset=err.offset;
              report.jobs[row].problem=err.code;report.jobs[row].problem_offset=err.offset;return false;
            }
          }
        }
        return !cancelled();
      };
      const auto replay_ranks = [&]() noexcept {
        // ALL complete scans precede this loop. Each rank is reconstructed
        // against its unchanged baseline, never against a preceding rank.
        for (unsigned pass = 0; pass < (weighted ? 2u : 1u); ++pass) {
        const bool evaluating = weighted && !pass;
        feedback->evaluating = evaluating;
        struct pass_timer {
          uint64_t* total; uint64_t start;
          ~pass_timer() { if (total) *total = clock_ns()-start; }
        } observed_time{weighted ? (evaluating ? &weighted->evaluation_ns : &weighted->import_ns) : nullptr,
                        weighted ? clock_ns() : 0};
        if (!weighted && feedback->evaluation) return materialize_import_waves(false);
        if (evaluating && !weighted->operation.novelty_coefficient) {
          if (!evaluate_native_costs()) return false;
          weighted->evaluation_complete=true;
          continue;
        }
        if (evaluating && feedback->evaluation) {
          if (!evaluate_waves()) return false;
          weighted->evaluation_complete=true;
          continue;
        }
        if (weighted && !evaluating && feedback->evaluation) return materialize_import_waves(true);
        uint64_t replay_count = max_moves;
        if (all) {
          replay_count = 0;
          for (size_t i = 0; i < count; ++i)
            if (const auto available = weighted ? (evaluating ? (weighted->shortlist_applied
                  ? weighted->shortlisted_candidates[i] : collect_jobs[i].report.pairs) : weighted->selected_count[i])
                                                : collect_jobs[i].report.ranked_moves; available > replay_count)
              replay_count = available;
        }
        for (size_t rank_index = 0; rank_index < size_t(replay_count); ++rank_index) {
          if (evaluating) {
            bool any{};
            for (size_t i = 0; i < count; ++i)
              if (weighted->shortlist_applied) any = any || rank_index<weighted->shortlisted_candidates[i];
              else if (rank_index < collect_jobs[i].report.pairs) {
                const auto& candidate = collect_jobs[i].candidates[rank_index];
                any = any || (candidate.scored && weighted_domain(collect_jobs[i].report.baseline_score,candidate.score,weighted->operation));
              }
            if (!any) continue; // LAST means actual entered evaluation batch.
          }
          feedback->rank = rank_index;
          if (evaluating) { weighted->evaluation_last = {}; for (auto& term : weighted->cost_last) term = {}; }
          else if (all) all->last = {}; // New ordinal, never stale copied effects.
          if (feedback->novelty) for (auto& term : feedback->novelty->last) term = {};
          auto& rank = feedback->rank_report(); rank.rank = rank_index;
          for (size_t i = 0; i < count; ++i) {
            auto& observed = rank.jobs[i];
            if (weighted) {
              if (evaluating) {
                if (weighted->shortlist_applied) {
                  if (rank_index>=weighted->shortlisted_candidates[i]) continue;
                  observed.selected=collect_jobs[i].ranks[rank_index];
                } else {
                  if (rank_index >= collect_jobs[i].report.pairs) continue;
                  const auto& candidate = collect_jobs[i].candidates[rank_index];
                  if (!candidate.scored || !weighted_domain(collect_jobs[i].report.baseline_score,candidate.score,weighted->operation)) continue;
                  observed.selected = {rank_index,candidate.src,candidate.dst,candidate.lca,candidate.score,candidate.ua_score};
                }
              } else {
                if (rank_index >= weighted->selected_count[i]) continue;
                observed.selected = weighted->selected[i][rank_index].move;
              }
            } else {
              if (rank_index >= collect_jobs[i].report.ranked_moves) continue;
              observed.selected = collect_jobs[i].ranks[rank_index];
            }
            observed.eligible = true; ++rank.eligible;
            // A native domain-qualified recipe precedes assignment and cost /
            // novelty filtering. Selected replay alone is not a fresh witness.
            if (evaluating || !weighted) stage_has_candidates = true;
          }
          if (!rank.eligible) continue;
          if (evaluating) ++weighted->evaluation_batches_attempted;
          else if (all) ++all->replay_batches_attempted;
          spr_trial_token tokens[4]{}; bool pending[4]{};
          bool replayed = true;
          for (size_t i = 0; i < count; ++i) {
            auto& observed = rank.jobs[i]; if (!observed.eligible) continue;
            if (cancelled()) { replayed = false; break; }
            spr_result move{}; const auto started = clock_ns();
            observed.begun = working[i]->begin_trial(observed.selected.src, observed.selected.dst,
              move, tokens[i], err);
            observed.begin_ns = clock_ns() - started;
            pending[i] = observed.begun;
            if (!observed.begun) {
              observed.problem = err.code; observed.problem_offset = err.offset;
              if (!fanout) {
                report.jobs[i].status = sampling_job_status::failed;
                report.jobs[i].problem = err.code; report.jobs[i].problem_offset = err.offset;
              }
              replayed = false; break;
            }
          }
          if (replayed) {
            replayed = assign(false);
            if (replayed && evaluating) ++weighted->evaluation_batches_verified;
            else if (replayed && all) ++all->replay_batches_verified;
            if (replayed && evaluating) {
              for (size_t i = 0; i < count; ++i) {
                auto& observed = rank.jobs[i]; if (!observed.eligible) continue;
                auto& term = weighted->cost_last[i]; term.attempted = true;
                const auto failed = [&]() noexcept {
                  observed.problem = err.code; observed.problem_offset = err.offset;
                  observed.assignment.problem = err.code; observed.assignment.problem_offset = err.offset;
                  replayed = false;
                };
                if (cancelled()) { failed(); break; }
                if (weighted->operation.novelty_coefficient) {
                  ++weighted->queries;
                  if (!feedback->merger.count_novel_tree_partitions(feedback->novelty_view,*values[i],
                        feedback->novelty_memory[i],term.query,err)) { failed(); break; }
                  if (weighted->operation.cost_policy==weighted_cost_policy::reference_nodes && term.query.unknown_leaves) {
                    fail(err,errc::invalid_graph,i,"reference node scoring requires the retained named universe"); failed(); break;
                  }
                }
                if (!weighted_collect_detail::cost(collect_jobs[i].report.baseline_score,observed.selected.score,
                      term.query.novel_partitions,weighted->operation.parsimony_coefficient,weighted_node_coefficient(weighted->operation),
                      term.parsimony_delta,term.cost,err)) { err.offset = i; failed(); break; }
                term.complete = true; term.negative = term.cost < 0; ++weighted->evaluated[i];
                if (term.negative) ++weighted->negative[i];
                if (!weighted_admitted(term.cost,weighted->operation)) continue;
                const resident_weighted_recipe recipe{observed.selected,term.parsimony_delta,term.cost,term.query.novel_partitions};
                if(!retain_weighted_recipe(weighted->selected[i],weighted->operation.max_moves,
                     weighted->selected_count[i],recipe,i,err)) {failed();break;}
              }
            }
            if (replayed && feedback->novelty) {
              auto& novelty = *feedback->novelty;
              const auto query_start = clock_ns();
              for (size_t i = 0; i < count; ++i) {
                auto& observed = rank.jobs[i]; if (!observed.eligible) continue;
                auto& term = novelty.last[i]; term.attempted = true;
                const auto failed = [&]() noexcept {
                  observed.problem = err.code; observed.problem_offset = err.offset;
                  observed.assignment.problem = err.code; observed.assignment.problem_offset = err.offset;
                  replayed = false;
                };
                if (cancelled()) { failed(); break; }
                ++novelty.queries;
                if (!feedback->merger.count_novel_tree_partitions(feedback->novelty_view,*values[i],
                      feedback->novelty_memory[i],term.query,err)) { failed(); break; }
                novelty.novel_partitions += term.query.novel_partitions;
                const auto baseline = collect_jobs[i].report.baseline_score;
                if (observed.selected.score >= baseline) {
                  fail(err,errc::invalid_graph,i,"novelty filter requires a strict profitable witness"); failed(); break;
                }
                term.parsimony_gain = baseline-observed.selected.score;
                if (!checked_mul(novelty.operation.novelty_penalty,term.query.novel_partitions,term.penalty_cost)) {
                  fail(err,errc::overflow,i,"novelty penalty product overflows"); failed(); break;
                }
                term.admitted = term.parsimony_gain > term.penalty_cost;
                if (term.admitted) ++novelty.admitted; else ++novelty.filtered;
              }
              novelty.total_ns += clock_ns()-query_start;
            }
          }
          error original = err;
          // ALL query scopes drained before resolving tokens; resolve EVERY
          // begun trial even on assignment, stop or sibling-begin failure.
          for (size_t i = 0; i < count; ++i) {
            if (!pending[i]) continue;
            auto& observed = rank.jobs[i]; error rollback_error{};
            const auto started = clock_ns();
            observed.rolled_back = working[i]->rollback_trial(tokens[i], rollback_error);
            observed.rollback_ns = clock_ns() - started;
            if (!observed.rolled_back) {
              observed.problem = rollback_error.code; observed.problem_offset = rollback_error.offset;
              if (replayed) original = rollback_error;
              replayed = false;
            }
          }
          if (!replayed) { err = original; return false; }
          if (cancelled()) return false;
          if (evaluating) {
            // No candidate can import during evaluation. All tokens have been
            // resolved before retiring borrowers/reusing the ASSIGNED budgets.
            for (size_t i = 0; i < count; ++i) if (values[i]) {
              values[i]->~graph(); memory_->deallocate(values[i]); values[i] = nullptr;
              projections[i]->~graph(); memory_->deallocate(projections[i]); projections[i] = nullptr;
            }
            for (auto& job : publication_jobs) job = {};
            ++weighted->evaluation_batches_completed;
          } else {
            if (!ingest(false)) return false;
            if (all) ++all->replay_batches_completed;
          }
        }
        if (evaluating) weighted->evaluation_complete = true;
        } // Complete evaluation across ALL rows before selected replay/import.
        return !cancelled();
      };
      const auto run_fanout = [&]() noexcept {
        // These are the walked owners, including normally stopped rows. A
        // collector never resamples or changes their trajectory RNG/spending.
        resident_sample_timer fanout_elapsed{fanout->total_ns};
        fanout->attempted = true;
        if(retained_packets){auto& preparation=fanout->parallel_scan.source_preparation;
          for(size_t row=0;row<count;++row){
            ++preparation.attempted;const auto began=clock_ns();
            const auto allocations=output_memory[row]->allocation_count(),copies=output_memory[row]->tracked_copy_bytes();
            compact_snapshot_metrics compact{};
            auto* allocation=memory_->allocate(sizeof(graph),err);
            bool ready{};
            if(allocation){fanout_sources[row]=::new(allocation)graph{};
              auto options=walk_jobs[row].options;options.memory=output_memory[row];options.root_boundary={};
              ready=snapshot_working_tree_compact(*working[row],*fanout_sources[row],options,compact,err);}
            preparation.total_ns+=clock_ns()-began;
            preparation.allocations+=output_memory[row]->allocation_count()-allocations;
            preparation.copy_bytes+=output_memory[row]->tracked_copy_bytes()-copies;
            if(compact.remap_bytes>preparation.remap_bytes)preparation.remap_bytes=compact.remap_bytes;
            if(!ready){auto& observed=fanout->jobs[row];observed.id=walk_jobs[row].id;
              observed.status=sampling_job_status::failed;observed.problem=err.code;observed.problem_offset=err.offset;return false;}
            ++preparation.completed;
          }
        }
        // Establish every row's actual scan radius before submitting ANY
        // collector. The explicit pair cap still bounds journals/history.
        for (size_t i = 0; i < count; ++i) {
          auto& observed = fanout->jobs[i]; observed.id = walk_jobs[i].id;
          if (fanout->radius_policy == fanout_radius_policy::endpoint_depth) {
            const bool measured = working_depth(*working[i],observed.endpoint_depth,err);
            observed.depth_known = measured;
            const bool scaled = measured && checked_mul(observed.endpoint_depth,2,observed.effective_radius);
            if (measured && !scaled)
              fail(err,errc::overflow,i,"endpoint fanout doubled depth overflows");
            if (!scaled) {
              observed.status = sampling_job_status::failed;
              observed.problem = err.code; observed.problem_offset = err.offset;
              return false;
            }
            if (!observed.effective_radius) observed.effective_radius = 1;
          } else observed.effective_radius = fanout->operation.radius;
        }
        for (size_t i = 0; i < count; ++i) {
          auto& job = collect_jobs[i]; const auto& previous = walk_jobs[i];
          job = {}; job.id = previous.id; job.working = working[i]; job.memory = scoring_rows.scratch(i,output_memory[i],indexed_fanout);
          job.options = previous.options; job.options.memory = job.memory; job.algorithm = previous.algorithm;
          job.operation = fanout->operation; job.leaf_access = previous.leaf_access;
          job.operation.radius = fanout->jobs[i].effective_radius;
          job.candidates = candidates.data() + i * size_t(candidate_cap);
          job.candidate_capacity = size_t(candidate_cap);
          job.ranks = ranks.data() + i * size_t(max_moves); job.rank_capacity = size_t(max_moves);
        }
        fanout->source_current_bytes = sources[0]->memory->current();
        fanout->controller_current_bytes = controller.current();
        const bool scanned = [&]() noexcept {
          if (!parallel_fanout) return executor.run_radius_spr_collect(collect_jobs,count,fanout->search,err);
          auto& phase=fanout->parallel_scan;phase.count=count;
          for(size_t row=0;row<count;++row){
            if(!fanout_sources[row])return fail(err,errc::invalid_graph,row,"parallel fanout has no verified SCAN SOURCE");
            const auto& endpoint=walk_jobs[row].report;resident_fanout_scan_report current{};
            ++phase.attempted_scans;
            const bool complete=fanout_bank.scan(executor,*fanout_sources[row],*working[row],collect_jobs[row],
              endpoint.score,endpoint.ua_score,current,err);
            sum_spr_batch(phase.total_batch,current.batch);fanout->search=phase.total_batch;
            const auto& n=current.native;
            if(n.scan.attempted||n.initialized_lanes||n.initialize_ns||!phase.attempted){
              phase.attempted=true;phase.last_row=row;phase.source_id=current.source_id;
              phase.native=n;phase.batch=current.batch;
              phase.packets=current.packets;
              for(size_t lane=0;lane<4;++lane)phase.lanes[lane]=current.lanes[lane];
            }
            if(!complete)return false;
            ++phase.completed_scans;
          }
          return true;
        }();
        for (size_t i = 0; i < count; ++i) {
          const auto& job = collect_jobs[i]; auto& observed = fanout->jobs[i];
          observed.id = job.id; observed.status = job.status;
          observed.problem = job.problem.code; observed.problem_offset = job.problem.offset;
          observed.search = job.report; fanout->ranked_moves += job.report.ranked_moves;
        }
        fanout->cancelled = fanout->search.cancelled != 0 ||
          (parallel_fanout && fanout->parallel_scan.native.scan.cancelled);
        report.cancelled = report.cancelled || fanout->cancelled;
        if (!scanned || cancelled()) {
          fanout->cancelled = fanout->cancelled || report.cancelled;
          return false;
        }
        for (size_t i = 0; i < count; ++i) {
          const auto& last = walk_jobs[i].report;
          const bool known = checkpoints ? checkpoints->final[i].score_known : last.score_known;
          const auto score = checkpoints ? checkpoints->final[i].score : last.score;
          const auto ua = checkpoints ? checkpoints->final[i].ua_score : last.ua_score;
          if (!known || !collect_jobs[i].report.baseline_scored ||
              collect_jobs[i].report.baseline_score != score || collect_jobs[i].report.baseline_ua_score != ua)
            return fail(err, errc::invalid_graph, i, "fanout baseline disagrees with the walked endpoint");
        }
        feedback->ranking = true;
        fanout->completed = [&]() noexcept {
          if (!parallel_fanout) return replay_ranks();
          // Compact snapshots enumerate increasing WORK IDs and Fitch retains
          // that source_id metadata. Translate only selected endpoints, without
          // a tombstone-sized inverse map or another candidate enumeration.
          const auto physical = [&](const graph* source,uint64_t id,uint64_t& out) noexcept {
            size_t low{},high=size_t(source->nodes.size());
            while (low<high) {
              const auto middle=low+(high-low)/2; const auto original=source->nodes[middle].source_id;
              if (original<0 || uint64_t(original)<id) low=middle+1; else high=middle;
            }
            if (low==source->nodes.size() || source->nodes[low].source_id<0 ||
                uint64_t(source->nodes[low].source_id)!=id)
              return fail(err,errc::invalid_graph,id,"fanout selected WORK coordinate is absent from endpoint SOURCE");
            out=low; return true;
          };
          auto& waves=fanout->materialization_waves;
          uint64_t available{},next_rank{};size_t next_row{};
          for(size_t row=0;row<count;++row)if(collect_jobs[row].report.ranked_moves>available)
            available=collect_jobs[row].report.ranked_moves;
          for (;next_rank<available;) {
            evaluation_wave_recipe recipes[4]{}; size_t size{};
            while (next_rank<available && size<size_t(fanout->materialization.lanes)) {
              const size_t row=next_row++;const uint64_t rank=next_rank;
              if(next_row==count){next_row=0;++next_rank;}
              const auto& job=collect_jobs[row];if(rank>=job.report.ranked_moves)continue;
              const auto* source=fanout_sources[row];
              if(!source||!source->finalized)return fail(err,errc::invalid_graph,row,"parallel fanout has no verified endpoint SOURCE");
              auto& recipe=recipes[size++];
              recipe={source,job.options,job.algorithm,job.ranks[rank],row,start+row,0,rank,job.report.pairs,job.report.ranked_moves};
              if (!physical(source,recipe.move.src,recipe.physical_src) || !physical(source,recipe.move.dst,recipe.physical_dst)) return false;
            }
            if(!size)break;
            if (cancelled()) return false;
            struct cleanup { evaluation_wave_group& bank; ~cleanup() { bank.retire(); } } cleanup{fanout_bank};
            const auto observe = [&]() noexcept {
              for (size_t i=0;i<size;++i) {
                const auto& lane=waves.last[i]; auto& rank=fanout->rank[size_t(lane.rank)];
                rank.rank=lane.rank;rank.jobs[size_t(lane.row)]=lane.replay;rank.eligible=0;
                for(size_t row=0;row<count;++row)rank.eligible+=rank.jobs[row].eligible;
                rank.source_current_bytes=0;
                for(size_t row=0;row<count;++row)rank.source_current_bytes+=fanout_sources[row]->memory->current();
                rank.controller_current_bytes=controller.current();
              }
            };
            const bool generated=fanout_bank.run(executor,recipes,size,0,err);
            report.cancelled=report.cancelled || waves.last_batch.cancelled!=0;
            observe();
            if (!generated) return false;
            bool proper[4]{}; // This retained producer has complete TREE sources.
            const bool prepared=fanout_bank.prepare(executor,recipes,proper,size,err);
            report.cancelled=report.cancelled || waves.last_preparation_batch.cancelled!=0;
            if (!prepared) {
              size_t failed{};
              while (failed<size && waves.last[failed].preparation_status!=merge_preparation_status::failed) ++failed;
              if (failed==size) {
                failed=0;
                while (failed+1<size && waves.last[failed].preparation_status==merge_preparation_status::succeeded) ++failed;
              }
              auto& lane=waves.last[failed];
              lane.replay.problem=lane.preparation.problem!=errc::none ? lane.preparation.problem : err.code;
              lane.replay.problem_offset=lane.preparation.problem!=errc::none ? lane.preparation.problem_offset : err.offset;
              observe(); return false;
            }
            for (size_t i=0;i<size;++i) {
              if (cancelled()) return false;
              auto& lane=waves.last[i]; auto& replay=lane.replay; auto& record=replay.assignment;
              feedback->rank=size_t(lane.rank);
              record.add_attempted=true; const auto began=clock_ns();
              record.added=feedback->merger.add_prepared(fanout_bank.preparation(i),lane.prepared_add,err);
              record.add_ns=clock_ns()-began;
              if (!record.added) {
                replay.problem=record.problem=err.code; replay.problem_offset=record.problem_offset=err.offset;
                observe(); return false;
              }
              feedback->added(false,size_t(lane.row)); observe();
            }
            ++waves.completed;
          }
          return !cancelled();
        }();
        fanout->cancelled = fanout->cancelled || report.cancelled;
        return fanout->completed;
      };
      const auto scan_weighted = [&]() noexcept {
        radius_spr_collect_job packed[4]{}; size_t rows[4]{}, active_count{};
        for (size_t i = 0; i < count; ++i) {
          auto& job = collect_jobs[i]; job.status = sampling_job_status::pending; job.problem = {}; job.report = {};
          auto& observed = collect->jobs[i]; observed.search = {}; observed.search_status = sampling_job_status::pending;
          observed.search_ns = 0;
          if (radii && !feedback->active_rows[i]) continue;
          rows[active_count] = i; packed[active_count++] = job;
        }
        if (!active_count) return true;
        collect->search_source_current_bytes = feedback->source_current(count);
        collect->search_controller_current_bytes = controller.current();
        bool scanned{};
        if (feedback->parallel) {
          // Same immutable baseline source as MAIN, not working.source() on
          // an evolved endpoint. ALL row journals complete before replay.
          report.search = {}; report.search.workers_requested = options_.workers;
          const auto began = clock_ns(); scanned = true;
          for (size_t j = 0; j < active_count; ++j) {
            const auto i = rows[j];
            sampling_spr_batch_metrics batch{};
            const bool complete = feedback->parallel->run(executor,*sources[i],packed[j],i,
              radii ? feedback->radius_stage : 0,radii ? radii->source_generation[i] : 0,batch,err);
            report.search.started = report.search.started || batch.started;
            if (batch.workers_used > report.search.workers_used) report.search.workers_used = batch.workers_used;
            report.search.submitted += batch.submitted; report.search.succeeded += batch.succeeded;
            report.search.failed += batch.failed; report.search.cancelled += batch.cancelled;
            if (batch.aggregate_reserved_bytes > report.search.aggregate_reserved_bytes)
              report.search.aggregate_reserved_bytes = batch.aggregate_reserved_bytes;
            if (!complete) { scanned = false; break; }
          }
          report.search.total_ns = clock_ns()-began; // Serial row calls, including lane cleanup.
        } else scanned = executor.run_radius_spr_collect(packed,active_count,report.search,err);
        for (size_t j = 0; j < active_count; ++j) {
          const auto i = rows[j]; collect_jobs[i] = packed[j]; const auto& job = collect_jobs[i];
          auto& observed = collect->jobs[i]; observed.status = observed.search_status = job.status;
          observed.problem = job.problem.code; observed.problem_offset = job.problem.offset;
          observed.search = job.report; observed.search_ns = job.report.total_ns;
        }
        report.cancelled = report.search.cancelled != 0 ||
          (feedback->parallel && radius_details->parallel.last.scan.cancelled);
        if (!scanned || cancelled()) return false;
        for (size_t j = 0; j < active_count; ++j) {
          const auto i = rows[j]; const auto& native = collect_jobs[i].report;
          if (feedback->baseline_last) {
            const auto& control=feedback->control_score(i);
            if (feedback->control_status(i)!=sampling_job_status::succeeded || !native.baseline_scored ||
                control.score!=native.baseline_score || control.ua_score!=native.baseline_ua_score)
              return fail(err,errc::invalid_graph,i,"automatic raw baseline disagrees with independent initial score");
          } else if (feedback->assignment(true,i).score != native.baseline_score ||
              feedback->assignment(true,i).ua_score != native.baseline_ua_score)
            return fail(err,errc::invalid_graph,i,"assigned feedback baseline disagrees with independent initial score");
        }
        if (feedback->shortlist && weighted) {
          uint64_t limit{}, eligible[4]{}, kept[4]{};
          if (!checked_mul(weighted->operation.max_moves,weighted->operation.novelty_coefficient ? 3 : 1,limit))
            return fail(err,errc::overflow,0,"automatic weighted shortlist limit overflows");
          for (size_t j=0;j<active_count;++j) {
            const auto i=rows[j]; auto& job=collect_jobs[i];
            for (uint64_t index=0;index<job.report.pairs;++index) {
              if (cancelled()) return false;
              const auto& candidate=job.candidates[size_t(index)];
              if (!candidate.scored || !weighted_domain(job.report.baseline_score,candidate.score,weighted->operation)) continue;
              ++eligible[i];
              const radius_spr_rank recipe{index,candidate.src,candidate.dst,candidate.lca,candidate.score,candidate.ua_score};
              size_t at{}; while (at<kept[i] && !raw_score_less(recipe,job.ranks[at])) ++at;
              if (at>=limit) continue;
              if (kept[i]<limit) ++kept[i];
              for (size_t k=size_t(kept[i])-1;k>at;--k) job.ranks[k]=job.ranks[k-1];
              job.ranks[at]=recipe;
            }
          }
          weighted->shortlist_applied=true; weighted->shortlist_limit=limit;
          for (size_t i=0;i<count;++i) {
            weighted->eligible_candidates[i]=eligible[i]; weighted->shortlisted_candidates[i]=kept[i];
          }
        }
        return replay_ranks();
      };
      const auto refresh_whole = [&](uint64_t next_radius) noexcept {
        size_t rows[4]{}, refresh_count{};
        for (size_t i = 0; i < count; ++i)
          if (!feedback->proper_sources[i] && !radii->row_complete[i]) rows[refresh_count++] = i;
        if (!refresh_count) return true;
        if (cancelled()) return false;
        auto& observed = radii->last_refresh; observed = {}; observed.attempted = true;
        observed.trigger_stage = feedback->radius_stage; observed.next_radius = next_radius;
        observed.generation = ++radii->refresh_attempts; observed.count = refresh_count;
        const auto refresh_started = clock_ns();
        const bool completed = [&]() noexcept {
          for (auto& job : publication_jobs) job = {}; // All prior scopes already drained.
          for (size_t j = 0; j < refresh_count; ++j) {
            const auto i = rows[j]; auto& row = observed.rows[i]; row.active = true;
            row.id = start+observed.generation*count+i; row.generation = observed.generation;
            row.old_depth = radii->depth[i]; row.old_bound = radii->radius_bound[i];
            row.retired_working = working[i]->metrics; report.jobs[i].working = working[i]->metrics;
            retire_work(radii->retired_work[i],working[i]->metrics); radii->working_ready[i] = false;
            working[i]->~working_tree(); ::new (static_cast<void*>(working[i])) working_tree{};
            // The source graph is replaced ONLY after its old WORK borrower.
            feedback->refresh_trees[i].~graph(); ::new (static_cast<void*>(feedback->refresh_trees+i)) graph{};
          }
          resident_current_tree_report prepared{};
          const bool built = build_current_trees(feedback->merger,executor,controller,
            *feedback->refresh_memory,working_memory,feedback->selected_memory,working,
            feedback->refresh_trees,rows,refresh_count,radii->operation.refresh_seed,start,
            count,observed.generation,prepared,err,feedback->sampling_policy,feedback->sampling_domain,
            feedback->verification,feedback->root_policy);
          observed.snapshot = prepared.snapshot; observed.preparation = prepared.preparation;
          observed.weight_preparation = prepared.weight_preparation;
          observed.rf_preparation = prepared.rf_preparation;
          observed.sampling = prepared.sampling; observed.assignment = prepared.assignment;
          observed.sampling_source_current_bytes = prepared.sampling_source_current_bytes;
          observed.sampling_controller_current_bytes = prepared.sampling_controller_current_bytes;
          observed.assignment_source_current_bytes = prepared.assignment_source_current_bytes;
          observed.assignment_controller_current_bytes = prepared.assignment_controller_current_bytes;
          for (size_t j = 0; j < refresh_count; ++j) {
            const auto i = rows[j]; const auto previous = observed.rows[i];
            observed.rows[i] = prepared.rows[i]; auto& row = observed.rows[i];
            row.old_depth = previous.old_depth; row.old_bound = previous.old_bound;
            row.retired_working = previous.retired_working;
            if (row.temporary_initialized) ++radii->temporary_initializations[i];
            if (row.assigned) { radii->private_whole_source[i] = true; radii->source_generation[i] = observed.generation; }
          }
          report.cancelled = report.cancelled || prepared.cancelled;
          if (!built) return false;
          if (cancelled()) return false;
          const auto remaining_stages = radii->operation.max_stages-feedback->radius_stage-1;
          uint64_t history{}, edge_history{};
          if (!checked_mul(pair_cap,2,history) || (weighted && !checked_add(history,weighted->operation.max_moves,history)) ||
              !checked_mul(history,remaining_stages,history) || !checked_mul(history,4,edge_history))
            return fail(err,errc::overflow,0,"refreshed remaining history overflows");
          for (size_t j = 0; j < refresh_count; ++j) {
            const auto i = rows[j]; const auto& tree = feedback->refresh_trees[i]; auto& row = observed.rows[i];
            if (!selected_depth(tree,controller,row.new_depth,err)) return false;
            if (!checked_mul(row.new_depth,2,row.new_bound)) return fail(err,errc::overflow,i,"refreshed radius bound overflows");
            uint64_t nodes{}, edges{};
            if (!checked_add(tree.nodes.size(),history,nodes) || nodes > uint64_t(__INT64_MAX__) || nodes > __SIZE_MAX__/(2*sizeof(uint64_t)) ||
                !checked_add(tree.edges.size(),edge_history,edges) || edges > uint64_t(__INT64_MAX__))
              return fail(err,errc::overflow,i,"refreshed TREE/history bounds overflow");
          }
          for (size_t j = 0; j < refresh_count; ++j) {
            if (cancelled()) return false;
            const auto i = rows[j]; auto& row = observed.rows[i]; const auto& tree = feedback->refresh_trees[i];
            sources[i] = &tree; feedback->selected_sources[i] = &tree;
            auto options = collect_jobs[i].options; options.memory = &working_memory[i];
            options.root_boundary = {&tree.genome_storage,tree.nodes[tree.root].genome};
            auto started = clock_ns(); row.initialized = working[i]->initialize(tree,options,err,{history});
            row.initialize_ns = clock_ns()-started;
            if (!row.initialized) { row.problem = err.code; row.problem_offset = err.offset; return false; }
            radii->working_ready[i] = true; ++radii->working_initializations[i];
            radii->depth[i] = row.new_depth; radii->radius_bound[i] = row.new_bound;
            radii->row_complete[i] = next_radius > row.new_bound; report.jobs[i].source = {};
            auto& job = collect_jobs[i]; job.working = working[i]; job.options = options; job.options.memory = job.memory;
          }
          working_fitch_job controls[4]{};
          for (size_t j = 0; j < refresh_count; ++j) {
            const auto i = rows[j]; auto& job = controls[j]; const auto& source_job = collect_jobs[i];
            job.id = start+i; job.input = working[i]; job.memory = output_memory[i]; job.options = source_job.options;
            job.options.memory = job.memory;
            job.algorithm = source_job.algorithm; job.mode = working_fitch_mode::direct; job.leaf_access = working_fitch_leaf_access::stream;
            observed.control_source_current_bytes += feedback->selected_memory[i].current();
          }
          observed.control_controller_current_bytes = controller.current();
          const bool controlled = executor.run_working_fitch(controls,refresh_count,observed.control,err);
          feedback->control_batch() = observed.control;
          for (size_t j = 0; j < refresh_count; ++j) {
            const auto i = rows[j]; const auto& job = controls[j]; auto& row = observed.rows[i];
            feedback->control_score(i) = job.direct; feedback->control_status(i) = job.status;
            row.controlled = job.status == sampling_job_status::succeeded;
            if (!row.controlled) { row.problem = job.problem.code; row.problem_offset = job.problem.offset; }
            else if (job.score != row.score || job.ua_score != row.ua_score) {
              row.controlled = false; row.problem = errc::invalid_graph; row.problem_offset = i;
              return fail(err,errc::invalid_graph,i,"refreshed raw baseline disagrees with fresh Fitch source");
            }
          }
          report.cancelled = report.cancelled || observed.control.cancelled != 0;
          if (!controlled || cancelled()) return false;
          return true;
        }();
        observed.complete = completed; observed.cancelled = report.cancelled; observed.total_ns = clock_ns()-refresh_started;
        if (!completed) { observed.problem = err.code; observed.problem_offset = err.offset; }
        else ++radii->refresh_completed;
        return completed;
      };
      if (fragments) {
        for (size_t i = 0; i < count; ++i) {
          auto& query = publication_jobs[i]; const auto& source_job = collect_jobs[i];
          query = {}; query.id = start+i; query.input = working[i]; query.memory = output_memory[i];
          query.options = source_job.options; query.algorithm = source_job.algorithm;
          query.options.memory = query.memory;
          query.mode = working_fitch_mode::direct; query.leaf_access = working_fitch_leaf_access::stream;
        }
        const bool scored = executor.run_working_fitch(publication_jobs,count,feedback->control_batch(),err);
        for (size_t i = 0; i < count; ++i) {
          feedback->control_score(i) = publication_jobs[i].direct;
          feedback->control_status(i) = publication_jobs[i].status;
          if (!scored) {
            auto& job = report.jobs[i]; job.status = publication_jobs[i].status;
            job.problem = publication_jobs[i].problem.code; job.problem_offset = publication_jobs[i].problem.offset;
          }
          publication_jobs[i] = {}; // Joined read-only query ends before graph/budget reuse.
        }
        report.cancelled = report.cancelled || feedback->control_batch().cancelled != 0;
        if (!scored || cancelled()) return false;
      }
      if (radii) {
        bool active[4]{}; feedback->active_rows = active; uint64_t current_radius = 2;
        for (size_t stage_index = 0; stage_index < size_t(radii->operation.max_stages); ++stage_index) {
          if (cancelled()) return false;
          size_t active_count{};
          for (size_t i = 0; i < count; ++i) {
            active[i] = current_radius <= radii->radius_bound[i];
            radii->row_complete[i] = !active[i]; active_count += active[i];
          }
          if (!active_count) { radii->radius_bound_reached = true; return true; }
          feedback->radius_stage = stage_index;
          auto& trace = radii->stages[stage_index]; trace.index = stage_index; trace.radius = current_radius;
          trace.active_count = active_count; trace.attempted = true; ++radii->attempted_stages;
          const auto stage_started = clock_ns();
          stage_has_candidates = false;
          // Reset observations/recipes, never their fixed source/WORK owners.
          auto& details = *radius_details;
          details.evaluation_complete = details.captured = false; details.partition_prefix = 0;
          details.evaluation_batches_attempted = details.evaluation_batches_verified = details.evaluation_batches_completed = 0;
          details.queries = details.evaluation_ns = details.import_ns = 0; details.evaluation_last = {};
          details.shortlist_applied=false; details.shortlist_limit=0;
          auto& common = *feedback->automatic;
          common.baseline_added = common.alternatives_added = 0;
          common.whole_baselines_added = common.fragment_baselines_added = common.whole_alternatives_added = common.fragment_alternatives_added = 0;
          common.replay_batches_attempted = common.replay_batches_verified = common.replay_batches_completed = 0;
          common.baseline_batch = {}; common.baseline_source_current_bytes = common.baseline_controller_current_bytes = 0;
          common.last = {}; report.search = {}; report.publication = {}; collect->radius = current_radius;
          collect->search_source_current_bytes = collect->search_controller_current_bytes = 0;
          collect->publication_source_current_bytes = collect->publication_controller_current_bytes = 0;
          for (size_t i = 0; i < count; ++i) {
            trace.active[i] = active[i]; trace.initial_node_slots[i] = working[i]->node_slots();
            trace.source_generation[i] = radii->source_generation[i];
            details.evaluated[i] = details.negative[i] = details.selected_count[i] = 0;
            details.eligible_candidates[i]=details.shortlisted_candidates[i]=0;
            details.cost_last[i] = {}; for (auto& recipe : details.selected[i]) recipe = {};
            common.baseline[i] = {}; common.alternatives_added_per_row[i] = 0;
            collect_jobs[i].operation.radius = current_radius;
            auto& job = report.jobs[i]; job.status = job.search_status = job.publication_status = sampling_job_status::pending;
            job.problem = errc::none; job.problem_offset = 0; job.search_ns = job.publication_ns = 0;
            collect->jobs[i].search = {}; job.compact = {}; job.reassignment = {}; job.validation = {};
          }
          const bool completed = [&]() noexcept {
            if (weighted && weighted->operation.novelty_coefficient) {
              if (!feedback->merger.capture_partition_view(feedback->novelty_view,err)) return false;
              weighted->captured = true; weighted->partition_prefix = feedback->novelty_view.partition_prefix;
            }
            if (!feedback->baseline_last && (!assign(true) || !ingest(true))) return false;
            if (!scan_weighted()) return false;
            // Every alternative borrower and trial has retired. Reuse MAIN's
            // ASSIGNED owners for this radius's baseline before any refresh.
            return !feedback->baseline_last || (assign(true) && ingest(true));
          }();
          trace.completed = completed; trace.cancelled = report.cancelled; trace.partition_prefix = details.partition_prefix;
          trace.baseline_added = common.baseline_added; trace.alternatives_added = common.alternatives_added;
          trace.novelty_queries = details.queries; trace.evaluation_batches = details.evaluation_batches_attempted;
          trace.import_batches = common.replay_batches_attempted; trace.total_ns = clock_ns()-stage_started;
          for (size_t i = 0; i < count; ++i) {
            trace.final_node_slots[i] = working[i]->node_slots();
            trace.pairs += collect->jobs[i].search.pairs; trace.scored_pairs += collect->jobs[i].search.scored_pairs;
            trace.scan_queries += collect->jobs[i].search.query_count; trace.evaluated += details.evaluated[i];
            trace.negative += details.negative[i]; trace.selected += details.selected_count[i];
          }
          radii->baseline_added += trace.baseline_added; radii->alternatives_added += trace.alternatives_added;
          if (!completed) { trace.problem = err.code; trace.problem_offset = err.offset; return false; }
          ++radii->completed_stages; bool remaining{};
          for (size_t i = 0; i < count; ++i) {
            if (active[i]) ++radii->completed_per_row[i];
            radii->row_complete[i] = current_radius > radii->radius_bound[i]/2;
            remaining = remaining || !radii->row_complete[i];
          }
          if (!remaining) { radii->radius_bound_reached = true; return true; }
          if (stage_index+1 == radii->operation.max_stages) { radii->stage_limit_reached = true; return true; }
          // remaining implies 2*radius<=some checked bound; no u64 wrap.
          if (!checked_mul(current_radius,2,current_radius))
            return fail(err,errc::overflow,0,"radius advance overflows");
          if (radii->operation.refresh_whole && stage_has_candidates && !refresh_whole(current_radius)) return false;
        }
        return true;
      }
      if (feedback && (!assign(true) || !ingest(true))) return false;
      if (checkpoints) {
        for (size_t k = 0; k < size_t(max_steps); ++k) {
          size_t rows[4]{}, active_count{};
          radius_spr_walk_job packed[4]{};
          auto& level = checkpoints->level[k]; level.index = k;
          for (size_t i = 0; i < count; ++i) {
            level.jobs[i].id = start + i;
            if (checkpoints->final[i].stopped) continue;
            rows[active_count] = i; packed[active_count] = walk_jobs[i];
            packed[active_count].report = {}; packed[active_count].problem = {};
            packed[active_count++].status = sampling_job_status::pending;
            level.jobs[i].active = true;
          }
          if (!active_count) break; // No invented count0 execution/level.
          resident_sample_timer level_elapsed{level.total_ns};
          feedback->rank = k;
          level.attempted = true; level.active_rows = active_count;
          ++checkpoints->attempted_levels;
          level.search_source_current_bytes = sources[0]->memory->current();
          level.search_controller_current_bytes = controller.current();
          walk->search_source_current_bytes = level.search_source_current_bytes;
          walk->search_controller_current_bytes = level.search_controller_current_bytes;
          const bool searched = [&]() noexcept {
            if (!parallel_fanout) return executor.run_radius_spr_walk(packed,active_count,level.search,err);
            auto& phase=fanout->checkpoint_walk;phase.attempted=true;phase.count=count;
            phase.main_history=radius_spr_walk_main_history::commits_only;
            auto& execution=phase.level[k];execution.attempted=true;execution.active_rows=active_count;
            ++phase.attempted_levels;
            for(size_t j=0;j<active_count;++j){const auto row=rows[j];auto& job=packed[j];
              auto& observed=execution.rows[row];observed.attempted=true;++execution.attempted_rows;
              if(!retained_packets&&!fanout_sources[row]){job.status=sampling_job_status::failed;
                fail(err,errc::invalid_graph,row,"parallel checkpoint has no verified CURRENT SOURCE");job.problem=err;return false;}
              const auto& baseline=feedback->assignment(true,row);
              const auto score=job.continuation.initialized ? job.continuation.score : baseline.score;
              const auto ua=job.continuation.initialized ? job.continuation.ua_score : baseline.ua_score;
              resident_parallel_walk_report current{};
              const bool complete=fanout_bank.walk(executor,fanout_sources[row],job,score,ua,
                ranks.data()+row*size_t(max_moves),size_t(max_moves),current,err);
              observed.completed=complete;observed.execution=current.execution;observed.packets=current.packets;observed.cohort=current.cohort;
              // No outer COUNT batch exists. Every submitted inner task has
              // joined before this coordinator call returns, including errors.
              level.joined=level.joined||current.execution.submitted!=0;
              if(current.execution.scan_calls){phase.last_level=k;phase.last_row=row;phase.source_id=current.source_id;
                phase.last_scan=current.last_scan;
                phase.last_packets=current.last_packets;phase.last_lookup=current.last_lookup;
                for(size_t lane=0;lane<4;++lane)phase.lanes[lane]=current.lanes[lane];}
              sum_walk_execution(execution.execution,current.execution);
              sum_walk_execution(phase.execution,current.execution);
              sum_walk_packets(execution.packets,current.packets);sum_walk_packets(phase.packets,current.packets);
              sum_walk_cohort(execution.cohort,current.cohort);sum_walk_cohort(phase.cohort,current.cohort);
              if(!complete)return false;
              ++execution.completed_rows;
            }
            execution.completed=true;++phase.completed_levels;return true;
          }();
          if(!parallel_fanout)level.joined=level.search.started;
          level.successful=searched;
          report.search = level.search; report.cancelled = level.search.cancelled != 0;
          // The joined records hold no live coroutine/query frames. Copy all
          // actual private prefixes BEFORE the all-row success/import barrier.
          for (size_t j = 0; j < active_count; ++j) {
            const auto i = rows[j]; walk_jobs[i] = packed[j];
            const auto& job = walk_jobs[i]; auto& row = level.jobs[i];
            row.segment = job.report; row.status = job.status;
            row.problem = job.problem.code; row.problem_offset = job.problem.offset;
            auto& observed = report.jobs[i];
            observed.status = observed.search_status = job.status;
            observed.problem = job.problem.code; observed.problem_offset = job.problem.offset;
            walk->jobs[i].search = job.report; observed.search_ns = job.report.total_ns;
            auto& final = checkpoints->final[i]; const auto& progress = job.continuation;
            final.initialized = progress.initialized; final.score_known = progress.score_known;
            final.search_status = job.status; final.problem = job.problem.code; final.problem_offset = job.problem.offset;
            final.rng_state = progress.rng_state; final.worsening_spent = progress.worsening_spent;
            final.score = progress.score; final.ua_score = progress.ua_score;
            final.accepted_steps += job.report.accepted_steps;
            row.ended = job.status == sampling_job_status::succeeded &&
                        (job.report.no_eligible || job.report.worsening_budget_exhausted);
            final.stopped = row.ended;
            report.cancelled=report.cancelled||job.status==sampling_job_status::cancelled;
          }
          if (!searched || cancelled()) return false;
          for (size_t j = 0; j < active_count; ++j) {
            const auto i = rows[j]; const auto& native = walk_jobs[i].report;
            if (!native.score_known)
              return fail(err, errc::invalid_graph, i, "successful checkpoint segment has no scored endpoint");
            if (!k && (feedback->assignment(true, i).score != native.initial_score ||
                       feedback->assignment(true, i).ua_score != native.initial_ua_score))
              return fail(err, errc::invalid_graph, i, "assigned checkpoint baseline disagrees with initial score");
            if (native.accepted_steps) {
              level.jobs[i].eligible = true; ++level.eligible;
              ++checkpoints->checkpoint_eligible;
            }
          }
          if (level.eligible) {
            // The one-step coordinator drained and retired the bank. Retire
            // only committed rows' prior CURRENT before reusing ASSIGNED.
            if(parallel_fanout)for(size_t i=0;i<count;++i)
              if(level.jobs[i].eligible&&fanout_sources[i]){
                fanout_sources[i]->~graph();memory_->deallocate(fanout_sources[i]);fanout_sources[i]=nullptr;
              }
            if (!assign(false)) return false;
            level.verified = true;
            if (cancelled() || !ingest(false)) return false;
          }
          level.completed = true; ++checkpoints->completed_levels;
        }
        if (cancelled()) return false;
        if(parallel_fanout)fanout->checkpoint_walk.completed=true;
        // Every committed endpoint was already imported at its level. Do NOT
        // assign/import a final endpoint again before the same-owner fanout.
        return !fanout || run_fanout();
      }
      if (weighted) return scan_weighted();
      if (minimum_mode || fragments) {
        auto observed_minimum = minimum_observation();
        observed_minimum.search_source_current_bytes = feedback ? feedback->source_current(count) : sources[0]->memory->current();
        observed_minimum.search_controller_current_bytes = controller.current();
      }
      const bool searched = walk ? [&]() noexcept {
        if(!parallel_fanout)return executor.run_radius_spr_walk(walk_jobs,count,report.search,err);
        auto& phase=walk->parallel_walk;phase.attempted=true;phase.count=count;
        phase.main_history=radius_spr_walk_main_history::commits_only;
        for(size_t row=0;row<count;++row){auto& job=walk_jobs[row];auto& observed=phase.rows[row];
          observed.attempted=true;++phase.attempted_rows;
          if(!phase.execution.scan_calls){phase.source_id=job.id;phase.last_row=row;}
          if(!retained_packets&&!fanout_sources[row]){job.status=sampling_job_status::failed;
            fail(err,errc::invalid_graph,row,"parallel WALK has no verified CURRENT SOURCE");job.problem=err;return false;}
          const auto& baseline=feedback->assignment(true,row);resident_parallel_walk_report current{};
          const bool complete=fanout_bank.walk(executor,fanout_sources[row],job,baseline.score,baseline.ua_score,
            ranks.data()+row*size_t(max_moves),size_t(max_moves),current,err);
          observed.completed=complete;observed.execution=current.execution;observed.packets=current.packets;observed.cohort=current.cohort;
          // A later preparation failure must not relabel an earlier physical
          // LAST. Only one scan/lanes copy survives the complete row prefix.
          if(current.execution.scan_calls||!phase.execution.scan_calls){
            phase.last_row=row;phase.source_id=current.source_id;phase.last_scan=current.last_scan;
            phase.last_packets=current.last_packets;phase.last_lookup=current.last_lookup;
            for(size_t lane=0;lane<4;++lane)phase.lanes[lane]=current.lanes[lane];
          }
          sum_walk_execution(phase.execution,current.execution);
          sum_walk_packets(phase.packets,current.packets);
          sum_walk_cohort(phase.cohort,current.cohort);
          if(!complete)return false;
          ++phase.completed_rows;
        }
        phase.completed=true;return true;
      }()
                          : collect ? executor.run_radius_spr_collect(collect_jobs, count, report.search, err)
                          : descent ? executor.run_radius_spr_descent(descent_jobs, count, report.search, err)
                          : best ? executor.run_radius_spr(best_jobs, count, report.search, err)
                                 : executor.run_retained_spr(search_jobs, count, report.search, err);
      for (size_t i = 0; i < count; ++i) {
        auto& observed = report.jobs[i];
        if (walk) {
          const auto& job = walk_jobs[i];
          observed.status = observed.search_status = job.status;
          observed.problem = job.problem.code; observed.problem_offset = job.problem.offset;
          walk->jobs[i].search = job.report; observed.search_ns = job.report.total_ns;
        } else if (collect) {
          const auto& job = collect_jobs[i];
          observed.status = observed.search_status = job.status;
          observed.problem = job.problem.code; observed.problem_offset = job.problem.offset;
          collect->jobs[i].search = job.report; observed.search_ns = job.report.total_ns;
        } else if (descent) {
          const auto& job = descent_jobs[i];
          observed.status = observed.search_status = job.status;
          observed.problem = job.problem.code; observed.problem_offset = job.problem.offset;
          descent->jobs[i].search = job.report; observed.search_ns = job.report.total_ns;
        } else if (best) {
          const auto& job = best_jobs[i];
          observed.status = observed.search_status = job.status;
          observed.problem = job.problem.code; observed.problem_offset = job.problem.offset;
          best->jobs[i].search = job.report; observed.search_ns = job.report.total_ns;
        } else {
          const auto& job = search_jobs[i]; auto& random_job = random->jobs[i];
          observed.status = observed.search_status = job.status;
          observed.problem = job.problem.code; observed.problem_offset = job.problem.offset;
          random_job.initial = job.initial;
          random_job.initial_rng_state = job.initial_rng_state; random_job.final_rng_state = job.final_rng_state;
          random_job.initial_node_slots = job.initial_node_slots; random_job.initial_edge_slots = job.initial_edge_slots;
          random_job.final_score = job.final_score; random_job.final_ua_score = job.final_ua_score;
          random_job.completed_trials = job.completed_trials; random_job.accepted = job.accepted;
          random_job.ties = job.ties; random_job.worse = job.worse; random_job.query_count = job.query_count;
          random_job.exhausted = job.exhausted; observed.search_ns = job.total_ns;
        }
      }
      report.cancelled=report.search.cancelled!=0;
      if(walk&&parallel_fanout)for(size_t row=0;row<count;++row)
        report.cancelled=report.cancelled||walk_jobs[row].status==sampling_job_status::cancelled;
      if (!searched || cancelled()) return false;
      if (descent || walk) for (size_t i = 0; i < count; ++i)
        if (!(walk ? walk_jobs[i].report.score_known : descent_jobs[i].report.score_known)) {
          auto& observed = report.jobs[i]; observed.status = sampling_job_status::failed;
          observed.problem = errc::invalid_graph; observed.problem_offset = i;
          return fail(err, errc::invalid_graph, i, "successful SPR descent has no scored endpoint");
        }
      if (feedback) for (size_t i = 0; i < count; ++i)
        if (feedback->assignment(true, i).score != (walk ? walk_jobs[i].report.initial_score : collect ? collect_jobs[i].report.baseline_score : descent_jobs[i].report.initial_score) ||
            feedback->assignment(true, i).ua_score != (walk ? walk_jobs[i].report.initial_ua_score : collect ? collect_jobs[i].report.baseline_ua_score : descent_jobs[i].report.initial_ua_score))
          return fail(err, errc::invalid_graph, i, "assigned feedback baseline disagrees with independent initial score");
      if (collect) {
        return replay_ranks();
      }
      if (feedback) for (size_t i = 0; i < count; ++i)
        if (walk ? walk_jobs[i].report.accepted_steps : descent_jobs[i].report.committed_epochs)
          ++feedback->descent->endpoint_eligible;
      if (parallel_fanout) for (size_t i=0;i<count;++i)
        if (walk_jobs[i].report.accepted_steps && fanout_sources[i]) {
          // End the baseline borrow before assigning a replacement endpoint
          // into the same ASSIGNED budget. Zero-step rows keep their SOURCE.
          fanout_sources[i]->~graph(); memory_->deallocate(fanout_sources[i]); fanout_sources[i]=nullptr;
        }
      if (!assign(false)) return false;
      if (cancelled()) return false;
      if (feedback) {
        if (!ingest(false)) return false;
        return !fanout || run_fanout();
      }

      object_handle committed[4]{};
      // Both phases joined/drained; this bounded noninterruptible commit has no
      // fallible operations. Never reset a reused free slot's ABA generation.
      for (size_t i = 0; i < count; ++i) {
        auto& object = objects_[slots[i]];
        memcpy(object.name, names[i], strlen(names[i]) + 1);
        object.value = values[i]; object.private_budget = output_memory[i];
        object.kind = output_kinds[i]; object.load_number = 0;
        report.jobs[i].output_budget = spr_budget(*output_memory[i]);
        values[i] = nullptr; output_memory[i] = nullptr;
        committed[i] = {slots[i], object.generation, this};
      }
      report.published = count;
      for (size_t i = 0; i < count; ++i) outputs[i] = committed[i];
      return true;
    }();
    // The radius journal is native-only; its aggregates were copied above.
    // Preserve every old random slot, including partial failed attempts.
    if (!radius_mode) for (size_t i = 0; i < count; ++i) if (search_jobs[i].trials)
      for (size_t j = 0; j < trials; ++j) random->jobs[i].trials[j] = search_jobs[i].trials[j];
  }
  // Executor and deferred jobs are gone. Destroy every source-borrowing
  // projection/working owner before observing/releasing its private budget.
  for (size_t i = 0; i < count; ++i) {
    if (best) best->jobs[i].scoring_budget = scoring_rows.observation(i);
    if (collect) collect->jobs[i].scoring_budget = scoring_rows.observation(i);
    // A shared walk/fanout SCORE owner has ONE history. Keep the existing
    // fanout field primary when that phase is indexed, otherwise the walk row.
    if (fanout && indexed_fanout) fanout->jobs[i].scoring_budget = scoring_rows.observation(i);
    else if (walk) walk->jobs[i].scoring_budget = scoring_rows.observation(i);
    if (projections[i]) { projections[i]->~graph(); memory_->deallocate(projections[i]); }
    if (working[i]) {
      if (!radii || radii->working_ready[i]) report.jobs[i].working = working[i]->metrics;
      working[i]->~working_tree(); memory_->deallocate(working[i]);
    }
    report.jobs[i].working_budget = spr_budget(working_memory[i]);
    if (values[i]) { values[i]->~graph(); memory_->deallocate(values[i]); }
    if (fanout_sources[i]) { fanout_sources[i]->~graph(); memory_->deallocate(fanout_sources[i]); }
    if (output_memory[i]) {
      report.jobs[i].output_budget = spr_budget(*output_memory[i]);
      if (!feedback) { output_memory[i]->~memory_budget(); memory_->deallocate(output_memory[i]); }
    }
  }
  report.controller = spr_budget(controller);
  return succeeded;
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
    memcpy(names[i], requested[i].destination, strlen(requested[i].destination) + 1);
  }
  bool reserved_slots[16]{};
  for (size_t i = 0; i < count; ++i) {
    uint32_t available{};
    if (!graph_slot(names[i], available, err)) { err.offset = i; return false; }
    for (size_t j = 0; j < i; ++j) if (!strcmp(names[i], names[j]))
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
      memcpy(object.name, names[i], strlen(names[i]) + 1);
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
bool workspace::run_prepared_imports(merge_dag& merger, const graph* const* sources,
                                      const size_t* first, const size_t* mapping,
                                      size_t count, size_t unique,
                                      resident_prepared_merge_report& prepared,
                                      merge_preparation_scope scope, error& err,
                                      bool retained) noexcept {
  auto& report = prepared.common;
  const auto cancelled = [&](uint64_t offset) noexcept {
    if (!options_.cancellation.stop_requested()) return false;
    report.cancelled = true;
    fail(err, errc::unsupported, offset, retained
      ? "retained prepared ingestion cancelled; accepted input prefix is retained"
      : "resident merge cancelled at a synchronous boundary; no result published");
    return true;
  };
  memory_budget controller{options_.controller_bytes};
  memory_budget preparation_memory[4]{memory_budget{options_.merge_preparation_bytes}, memory_budget{options_.merge_preparation_bytes},
                                     memory_budget{options_.merge_preparation_bytes}, memory_budget{options_.merge_preparation_bytes}};
  bool imported{};
  {
    merge_preparation inputs[4]{}; merge_preparation_job jobs[4]{};
    sampling_executor executor{};
    imported = [&]() noexcept {
      for (size_t i = 0; i < unique; ++i) {
        jobs[i].id = first[i]; jobs[i].source = sources[first[i]]; jobs[i].output = &inputs[i];
        jobs[i].scope = scope;
        jobs[i].options = {.memory=&preparation_memory[i], .storage=options_.storage, .workers=1,
                           .max_nodes=options_.max_nodes, .max_edges=options_.max_edges};
      }
      const sampling_batch_options batch_options{.memory=&controller, .workers=options_.workers,
        .aggregate_owned_bytes=options_.aggregate_bytes, .cancellation=options_.cancellation};
      if (!executor.initialize(unique, batch_options, err)) return false;
      for (size_t i = 0; i < unique; ++i) {
        bool first_budget = true;
        for (size_t k = 0; k < i; ++k)
          if (sources[first[k]]->memory == sources[first[i]]->memory) first_budget = false;
        if (first_budget && !checked_add(prepared.source_current_bytes,
              sources[first[i]]->memory->current(), prepared.source_current_bytes))
          return fail(err, errc::overflow, i, "prepared merge source CURRENT overflow");
      }
      prepared.controller_current_bytes = controller.current();
      if (!executor.run_merge_preparation(jobs, unique, prepared.batch, err)) {
        if (prepared.batch.cancelled) report.cancelled = true;
        return false;
      }
      for (size_t i = 0; i < count; ++i) {
        if (cancelled(i)) return false;
        auto& input = report.inputs[i]; input.attempted = true;
        const auto add_start = clock_ns();
        const bool added = merger.add_prepared(inputs[mapping[i]], prepared.imports[i], err);
        input.add_ns = clock_ns() - add_start;
        if (!added) { input.problem = err.code; input.problem_offset = err.offset; return false; }
        input.added = true; ++report.added;
      }
      return true;
    }();
    for (size_t i = 0; i < unique; ++i) {
      prepared.preparations[i].status = jobs[i].status;
      prepared.preparations[i].preparation = jobs[i].report;
    }
  } // Join/frame records, executor and all borrowed preparations retire.
  for (size_t i = 0; i < unique; ++i) prepared.preparations[i].memory = merge_budget(preparation_memory[i]);
  prepared.controller = merge_budget(controller);
  return imported;
}
bool workspace::merge_graphs(const char* destination, const object_handle* requested, size_t count,
                            object_handle& result, resident_merge_report& report, error& err) noexcept {
  return merge_graphs_impl(destination, requested, count, result, report, nullptr,
                           merge_preparation_scope::genomes_only, err);
}
bool workspace::merge_graphs_prepared(const char* destination, const object_handle* requested, size_t count,
                                     object_handle& result, resident_prepared_merge_report& report, error& err) noexcept {
  return merge_graphs_prepared(destination, requested, count, merge_preparation_scope::genomes_only,
                               result, report, err);
}
bool workspace::merge_graphs_prepared(const char* destination, const object_handle* requested, size_t count,
                                     merge_preparation_scope scope, object_handle& result,
                                     resident_prepared_merge_report& report, error& err) noexcept {
  if (scope != merge_preparation_scope::genomes_only && scope != merge_preparation_scope::structural)
    return fail(err, errc::invalid_graph, 0, "invalid merge preparation scope");
  // A result inside the reset/copied report cannot also remain unchanged on
  // failure. Reject that incompatible output alias before touching either.
  const auto result_address = reinterpret_cast<uintptr_t>(&result);
  const auto report_address = reinterpret_cast<uintptr_t>(&report);
  if (result_address <= report_address ? report_address - result_address < sizeof(result)
                                       : result_address - report_address < sizeof(report))
    return fail(err, errc::invalid_graph, 0, "prepared merge result overlaps its report");
  // Valid typed requests may be borrowed from this report, or result may alias
  // an external input handle. Stage them before reset or eventual publication.
  object_handle staged[4]{};
  const object_handle* inputs = requested;
  if (requested && count && count <= 4) {
    for (size_t i = 0; i < count; ++i) staged[i] = requested[i];
    inputs = staged;
  }
  report = {};
  return merge_graphs_impl(destination, inputs, count, result, report.common, &report, scope, err);
}
bool workspace::merge_graphs_impl(const char* destination, const object_handle* requested, size_t count,
                                 object_handle& result, resident_merge_report& report,
                                 resident_prepared_merge_report* prepared,
                                 merge_preparation_scope scope, error& err) noexcept {
  report = {};
  resident_merge_timer elapsed{report.total_ns};
  report.count = count; report.workers_requested = options_.workers;
  if (!requested || !count || count > 4)
    return fail(err, errc::resource_limit, 0, "resident merge needs 1..4 ordered source handles");
  if (!valid_name(destination))
    return fail(err, errc::malformed, 0, "invalid merge destination (identifier, at most 63 bytes)");
  char name[64]{}; memcpy(name, destination, strlen(destination) + 1);
  object_handle handles[4]{}; const graph* sources[4]{};
  for (size_t i = 0; i < count; ++i) { handles[i] = requested[i]; report.inputs[i].source = handles[i]; }
  uint32_t slot{}; if (!graph_slot(name, slot, err)) return false;
  for (size_t i = 0; i < count; ++i) {
    sources[i] = graph_view(handles[i], err); if (!sources[i]) { err.offset = i; return false; }
    if (objects_[handles[i].slot].kind == object_kind::anchored_fragment)
      return fail(err, errc::unsupported, i, "anchored fragments cannot enter ordinary complete-graph merging");
    if (!sources[i]->finalized || sources[i]->root >= sources[i]->nodes.size() ||
        sources[i]->nodes.size() > options_.max_nodes || sources[i]->edges.size() > options_.max_edges)
      return fail(err, errc::resource_limit, i, "merge source exceeds workspace graph bounds");
  }
  size_t unique{}; size_t first[4]{}, mapping[4]{};
  if (prepared) {
    for (size_t i = 0; i < count; ++i) {
      size_t index = unique;
      for (size_t k = 0; k < unique; ++k) {
        const auto& prior = handles[first[k]];
        if (handles[i].owner == prior.owner && handles[i].slot == prior.slot && handles[i].generation == prior.generation) {
          index = k; break;
        }
      }
      if (index == unique) {
        first[unique] = i;
        prepared->preparations[unique].source = handles[i];
        prepared->preparations[unique].input_index = i;
        ++unique;
      }
      mapping[i] = index; prepared->input_to_preparation[i] = index;
    }
    prepared->unique_sources = unique;
    if (!options_.controller_bytes || !options_.merge_preparation_bytes)
      return fail(err, errc::resource_limit, 0, "prepared merge requires positive controller/preparation limits");
  }
  if (!options_.workers || options_.workers > 64 || !options_.max_nodes || !options_.merge_bytes || !options_.output_bytes)
    return fail(err, errc::resource_limit, 0, "invalid resident merge worker/graph/private-budget plan");
  workspace_snapshot snapshot{}; if (!list_objects(snapshot, err)) return false;
  uint64_t reservation{};
  if (!checked_add(snapshot.reserved_bytes, options_.merge_bytes, reservation) ||
      !checked_add(reservation, options_.output_bytes, reservation))
    return fail(err, errc::overflow, 0, "resident merge aggregate reservation overflow");
  if (prepared) {
    uint64_t private_limits{};
    if (!checked_mul(unique, options_.merge_preparation_bytes, private_limits) ||
        !checked_add(reservation, options_.controller_bytes, reservation) ||
        !checked_add(reservation, private_limits, reservation))
      return fail(err, errc::overflow, 0, "prepared merge aggregate reservation overflow");
    prepared->controller.limit_bytes = options_.controller_bytes;
    for (size_t i = 0; i < unique; ++i) prepared->preparations[i].memory.limit_bytes = options_.merge_preparation_bytes;
  }
  report.reserved_bytes = reservation;
  if (reservation > options_.aggregate_bytes)
    return fail(err, errc::resource_limit, 0, "resident merge/output limits exceed aggregate capacity");
  report.merger.limit_bytes = options_.merge_bytes; report.output.limit_bytes = options_.output_bytes;
  auto cancelled = [&](uint64_t offset) noexcept {
    if (!options_.cancellation.stop_requested()) return false;
    report.cancelled = true;
    fail(err, errc::unsupported, offset, "resident merge cancelled at a synchronous boundary; no result published");
    return true;
  };
  // A prestopped, otherwise admitted call does not acquire any private or main
  // storage. No cancellation callback can destroy a synchronous native kernel.
  if (cancelled(0)) return false;

  memory_budget merge_memory{options_.merge_bytes};
  memory_budget* output_memory{}; graph* value{};
  bool succeeded{};
  {
    merge_dag merger{};
    succeeded = [&]() noexcept {
      load_options merge_options{.memory=&merge_memory, .storage=options_.storage, .workers=1,
                                 .max_nodes=options_.max_nodes, .max_edges=options_.max_edges};
      report.workers_used = 1;
      const auto initialize_start = clock_ns();
      const bool initialized = merger.initialize(merge_options, err);
      report.initialize_ns = clock_ns() - initialize_start;
      if (!initialized) return false;
      if (prepared) {
        if (!run_prepared_imports(merger, sources, first, mapping, count, unique, *prepared, scope, err)) return false;
      } else for (size_t i = 0; i < count; ++i) {
        if (cancelled(i)) return false;
        auto& input = report.inputs[i]; input.attempted = true;
        const auto add_start = clock_ns();
        const bool added = merger.add(*sources[i], err);
        input.add_ns = clock_ns() - add_start;
        if (!added) { input.problem = err.code; input.problem_offset = err.offset; return false; }
        input.added = true; ++report.added;
      }
      if (cancelled(count)) return false;
      auto* budget_allocation = memory_->allocate(sizeof(memory_budget), err);
      if (!budget_allocation) return false;
      output_memory = ::new (budget_allocation) memory_budget{options_.output_bytes};
      auto* graph_allocation = memory_->allocate(sizeof(graph), err);
      if (!graph_allocation) return false;
      value = ::new (graph_allocation) graph{};
      load_options output_options{.memory=output_memory, .storage=options_.storage, .workers=1,
                                  .max_nodes=options_.max_nodes, .max_edges=options_.max_edges};
      if (cancelled(count)) return false;
      report.snapshot_attempted = true;
      if (!merger.snapshot(*value, output_options, err)) return false;
      report.snapshot_complete = true;
      report.output_nodes = value->nodes.size(); report.output_edges = value->edges.size();
      report.output_mutations = value->mutations.size(); report.output_alleles = value->alleles.size();
      if (cancelled(count)) return false;
      const auto validation_start = clock_ns();
      const bool valid = validate_semantics(*value, output_options, err, &report.validation);
      report.validation_ns = clock_ns() - validation_start;
      if (!valid) return false;
      report.validated = true;
      if (cancelled(count)) return false;

      // One noninterruptible publication. Preserve this slot's existing
      // generation, including after a previous owner was explicitly dropped.
      auto& object = objects_[slot];
      memcpy(object.name, name, strlen(name) + 1);
      object.value = value; object.private_budget = output_memory;
      object.kind = object_kind::merged_result; object.load_number = 0;
      report.published = 1; result = {slot, object.generation, this};
      return true;
    }();
    // Native successful prefix/work survives, not the temporary source-count
    // owner. Snapshot failure alone is not poison, but is still discarded here.
    report.merge = merger.metrics;
  }
  report.merger = merge_budget(merge_memory);
  if (!succeeded && value) { value->~graph(); memory_->deallocate(value); value = nullptr; }
  if (output_memory) {
    report.output = merge_budget(*output_memory);
    if (!succeeded) { output_memory->~memory_budget(); memory_->deallocate(output_memory); }
  }
  return succeeded;
}
bool workspace::valid_run(run_handle handle, error& err) const noexcept {
  return (handle.owner == this && run_ && handle.generation == run_generation_) ||
    fail(err, errc::invalid_graph, 0, "invalid, foreign or stale retained-search handle");
}
bool workspace::lookup_run(const char* name, run_handle& result, error& err) const noexcept {
  if (!valid_name(name)) return fail(err, errc::malformed, 0, "invalid search name (identifier, at most 63 bytes)");
  if (!run_ || strcmp(name, run_->name)) return fail(err, errc::invalid_graph, 0, "unknown retained search or wrong object kind");
  result = {run_generation_, this}; return true;
}
const anchored_retained_session* workspace::search_view(run_handle handle, error& err) const noexcept {
  return valid_run(handle, err) ? &run_->session : nullptr;
}
bool workspace::begin_run(const char* name, object_handle source_handle, const uint64_t* roots, size_t root_count,
                          uint64_t waves, uint64_t trials, uint64_t seed, run_handle& result, error& err) noexcept {
  if (!valid_genome_access(options_.genome_access))
    return fail(err, errc::invalid_graph, 0, "invalid Fitch genome access policy");
  if (!valid_emission(options_.emission))
    return fail(err, errc::invalid_graph, 0, "invalid Fitch emission policy");
  if (!valid_name(name)) return fail(err, errc::malformed, 0, "invalid search name (identifier, at most 63 bytes)");
  if(native_chart_name_is(name))return fail(err,errc::invalid_graph,0,"search name is occupied by a native chart session");
  if (merger_name() && !strcmp(merger_name(), name))
    return fail(err, errc::invalid_graph, 0, "search name is occupied by a retained merger");
  if (rs_part_bank_name() && !strcmp(rs_part_bank_name(), name))
    return fail(err, errc::invalid_graph, 0, "search name is occupied by an RS part bank");
  if (rs_spr_session_name() && !strcmp(rs_spr_session_name(), name))
    return fail(err, errc::invalid_graph, 0, "search name is occupied by an RS SPR session");
  if (rs_descent_session_name() && !strcmp(rs_descent_session_name(), name))
    return fail(err,errc::invalid_graph,0,"search name is occupied by an RS descent session");
  if (rs_chart_session_name() && !strcmp(rs_chart_session_name(), name))
    return fail(err,errc::invalid_graph,0,"search name is occupied by an RS chart session");
  if (rs_chart_builder_name() && !strcmp(rs_chart_builder_name(), name))
    return fail(err,errc::invalid_graph,0,"search name is occupied by an RS chart builder");
  if (rs_local_domain_name() && !strcmp(rs_local_domain_name(), name))
    return fail(err,errc::invalid_graph,0,"search name is occupied by a local RS domain");
  if (run_ && run_->phase != run_phase::finalized) return fail(err, errc::invalid_graph, 0, "active or failed search cannot be replaced; cleanup required");
  for (const auto& object : objects_) if (object.occupied() && !strcmp(object.name, name))
    return fail(err, errc::invalid_graph, 0, object.fold?"search name is occupied by an RS fold":"search name is occupied by a graph");
  const auto* source = graph_view(source_handle, err); if (!source) return false;
  if (objects_[source_handle.slot].kind != object_kind::sampled_tree && objects_[source_handle.slot].kind != object_kind::fitch_tree && objects_[source_handle.slot].kind != object_kind::imported_tree)
    return fail(err, errc::invalid_graph, 0, "begin requires an independently owned eligible sampled/Fitch tree; sample first");
  if (root_count != 4 || !roots || !waves || waves > 4 || !trials || trials > 8 ||
      (options_.workers != 1 && options_.workers != 4) || !options_.controller_bytes ||
      !options_.seed_bytes || !options_.working_bytes || !options_.score_bytes || !options_.merge_bytes || !options_.output_bytes ||
      !options_.max_search_nodes || !options_.max_search_leaves || !options_.attempts || !options_.tile_sites ||
      !options_.max_active_sites || !options_.max_node_site_work)
    return fail(err, errc::resource_limit, 0, "invalid bounded search plan (four roots, waves1..4, trials1..8, workers1|4, positive limits)");
  uint64_t root_values[4]{};
  for (size_t i = 0; i < 4; ++i) {
    root_values[i] = roots[i];
    if (root_values[i] >= source->nodes.size() || root_values[i] == source->root)
      return fail(err, errc::invalid_graph, i, "search root must be a non-UA sampled-runtime node index");
  }
  if (run_generation_ == __UINT64_MAX__) return fail(err, errc::overflow, 0, "retained-search generation exhausted");
  uint64_t reservation{};
  if (!run_reservation(options_, reservation)) return fail(err, errc::overflow, 0, "retained-search quota overflow");
  if (!admission(reservation, true, err)) return false;
  // Valid replacement retires finalized state before acquiring new private
  // owners; staging two complete searches would violate the reservation.
  if (run_) { run_->~run_owner(); memory_->deallocate(run_); run_ = nullptr; ++run_generation_; }
  auto* allocation = memory_->allocate(sizeof(run_owner), err); if (!allocation) return false;
  auto* candidate = ::new (allocation) run_owner{options_.controller_bytes};
  candidate->source = source_handle; candidate->waves = waves; candidate->trials = trials; candidate->reservation = reservation;
  memcpy(candidate->name, name, strlen(name) + 1);
  anchored_retained_session_options options{};
  options.graphs = {.memory=&candidate->controller, .storage=options_.storage, .workers=options_.workers,
                    .max_nodes=options_.max_nodes, .max_edges=options_.max_edges};
  options.algorithm.tile_sites = options_.tile_sites;
  options.algorithm.max_active_sites = options_.max_active_sites;
  options.algorithm.max_node_site_work = options_.max_node_site_work;
  options.algorithm.genome_access = options_.genome_access;
  options.algorithm.emission = options_.emission;
  options.algorithm.max_journal_entries = options_.max_journal_entries;
  options.batch = {.memory=&candidate->controller, .workers=options_.workers, .aggregate_owned_bytes=options_.aggregate_bytes,
                   .cancellation=options_.cancellation};
  options.roots = root_values; options.root_count = root_count; options.waves = waves; options.width = 4; options.groups = 1;
  options.generation = source_handle.generation;
  options.operation = {.trials=trials, .seed=seed, .attempts=options_.attempts};
  options.max_nodes = options_.max_search_nodes; options.max_leaves = options_.max_search_leaves;
  options.seed_bytes = options_.seed_bytes; options.working_bytes = options_.working_bytes;
  options.score_bytes = options_.score_bytes; options.merge_bytes = options_.merge_bytes;
  options.publication_stride = 1;
  if (!candidate->session.initialize(*source, options, err)) {
    candidate->~run_owner(); memory_->deallocate(candidate); return false;
  }
  run_ = candidate; result = {run_generation_, this}; return true;
}
bool workspace::advance(run_handle handle, error& err) noexcept {
  if (!valid_run(handle, err)) return false;
  if (run_->phase == run_phase::failed || run_->phase == run_phase::finalized || run_->phase == run_phase::exhausted)
    return fail(err, errc::invalid_graph, 0, "retained search is failed, finalized or all planned waves already ran");
  const auto before = run_->session.metrics();
  if (!run_->session.run_wave(err)) {
    const auto after = run_->session.metrics();
    // Invalid phase/admission preflight must preserve state/views. An accepted
    // failure is terminal and can have a diagnostic committed merge prefix.
    if (run_->session.terminal() || after.attempted_waves != before.attempted_waves) {
      run_->phase = run_phase::failed; run_->problem = err.code; run_->problem_offset = err.offset;
    }
    return false;
  }
  const auto after = run_->session.metrics();
  run_->phase = after.completed_waves == run_->waves ? run_phase::exhausted : run_phase::active;
  return true;
}
bool workspace::inspect(run_handle handle, run_stats& result, error& err) const noexcept {
  if (!valid_run(handle, err)) return false;
  const auto& owner = *run_; const auto m = owner.session.metrics();
  run_stats observed{};
  observed.handle = handle; observed.source = owner.source; observed.phase = owner.phase;
  observed.planned_waves = owner.waves; observed.planned_trials = owner.waves * owner.trials * 4;
  observed.attempted_waves = m.attempted_waves; observed.completed_waves = m.completed_waves;
  observed.completed_trials = m.completed_trials; observed.query_count = m.query_count; observed.accepted = m.accepted;
  observed.ties = m.ties; observed.worse = m.worse; observed.exhausted = m.exhausted;
  observed.planned_publications = m.planned_publications; observed.requested_publications = m.requested_publications;
  observed.committed_publications = m.committed; observed.generation = m.generation;
  observed.owned_bytes = owned_bytes(); observed.reserved_bytes = reserved_bytes();
  observed.failed_jobs = m.failed; observed.cancelled_jobs = m.cancelled;
  observed.problem = owner.problem; observed.problem_offset = owner.problem_offset;
  observed.owned_peak_upper_bound_bytes = owned_peak_bytes();
  size_t count{}; const auto* journal = owner.session.wave_journal(count);
  if (count) observed.last_wave_committed = journal[count - 1].committed;
  result = observed; return true;
}
bool workspace::finish(const char* name, run_handle handle, object_handle& result, error& err) noexcept {
  if (!valid_run(handle, err)) return false;
  uint32_t slot{}; if (!graph_slot(name, slot, err)) return false;
  const auto m = run_->session.metrics();
  if (run_->phase == run_phase::failed || run_->phase == run_phase::finalized || !m.completed_waves ||
      m.completed_waves != m.attempted_waves)
    return fail(err, errc::invalid_graph, 0, "finish requires a nonfailed completed wave prefix and finalizes it only once");
  if (!admission(0, false, err)) return false;
  auto* budget_allocation = memory_->allocate(sizeof(memory_budget), err); if (!budget_allocation) return false;
  auto* output_memory = ::new (budget_allocation) memory_budget{options_.output_bytes};
  auto* graph_allocation = memory_->allocate(sizeof(graph), err);
  if (!graph_allocation) { output_memory->~memory_budget(); memory_->deallocate(output_memory); return false; }
  auto* value = ::new (graph_allocation) graph{};
  load_options options{.memory=output_memory, .storage=options_.storage, .workers=options_.workers,
                       .max_nodes=options_.max_nodes, .max_edges=options_.max_edges};
  if (!run_->session.snapshot_merged(*value, options, err)) {
    value->~graph(); memory_->deallocate(value); output_memory->~memory_budget(); memory_->deallocate(output_memory);
    if (run_->session.terminal()) { run_->phase = run_phase::failed; run_->problem = err.code; run_->problem_offset = err.offset; }
    return false;
  }
  auto& object = objects_[slot]; memcpy(object.name, name, strlen(name) + 1);
  object.value = value; object.private_budget = output_memory; object.kind = object_kind::merged_result; object.load_number = 0;
  run_->reservation -= options_.output_bytes; run_->phase = run_phase::finalized;
  result = {slot, object.generation, this}; return true;
}

bool workspace::inventory(object_handle handle, const clade_query& requested, clade_row* rows,
                          size_t capacity, clade_page& result, error& err) noexcept {
  // Copy first: no query or caller output is retained by the workspace.
  const auto query = requested;
  const auto* source = graph_view(handle, err); if (!source) return false;
  if (objects_[handle.slot].kind != object_kind::sampled_tree && objects_[handle.slot].kind != object_kind::fitch_tree && objects_[handle.slot].kind != object_kind::imported_tree)
    return fail(err, errc::invalid_graph, 0, "clades requires a sampled/Fitch tree; sample the loaded or merged DAG first");
  if (query.cursor > source->nodes.size() || query.min_leaves < 2 || query.max_leaves < query.min_leaves ||
      !query.scan_nodes || !query.limit || query.limit > 64 || capacity < query.limit || !rows ||
      reinterpret_cast<uintptr_t>(rows) % alignof(clade_row) ||
      reinterpret_cast<uintptr_t>(rows) > __UINTPTR_MAX__ - query.limit * sizeof(clade_row))
    return fail(err, errc::resource_limit, 0, "invalid clade page (cursor0..N, min2..max, positive scan, rows1..64 and sufficient buffer)");
  if (!source->finalized || source->nodes.size() > options_.max_nodes || source->edges.size() > options_.max_edges ||
      !options_.workers || options_.workers > 64 || !options_.max_search_nodes || !options_.max_search_leaves)
    return fail(err, errc::resource_limit, 0, "clade source or local bounds exceed workspace limits");
  if (!admission(0, false, err)) return false;

  clade_page page{}; page.source = handle;
  page.source_nodes = source->nodes.size(); page.source_edges = source->edges.size();
  anchored_source temporary{}; const anchored_source* atlas{};
  if (run_ && run_->source.owner == this && run_->source.slot == handle.slot && run_->source.generation == handle.generation) {
    const auto* existing = run_->session.atlas();
    if (existing && existing->source() == source && existing->generation() == handle.generation) atlas = existing;
  }
  page.reused_atlas = atlas != nullptr;
  if (!atlas) {
    load_options options{.memory=memory_, .storage=options_.storage, .workers=options_.workers,
                         .max_nodes=options_.max_nodes, .max_edges=options_.max_edges};
    const auto started = clock_ns();
    if (!temporary.initialize(*source, handle.generation, options, err)) return false;
    page.prepare_ns = clock_ns() - started;
    page.prepared_nodes = page.source_nodes; page.prepared_edges = page.source_edges;
    atlas = &temporary;
  }
  page.index_bytes = atlas->metrics().index_bytes;
  clade_row staged[64]{};
  const auto effective_max = query.max_leaves < options_.max_search_leaves ? query.max_leaves : options_.max_search_leaves;
  const auto started = clock_ns(); auto cursor = query.cursor;
  while (cursor < page.source_nodes && page.examined < query.scan_nodes && page.row_count < query.limit) {
    const auto id = cursor++; ++page.examined;
    const auto& node = source->nodes[id];
    if (id == source->root || node.kind != node_kind::inner) continue;
    const auto leaves = atlas->subtree_leaves(id), nodes = atlas->subtree_nodes(id);
    uint64_t fragment_nodes{};
    if (leaves < query.min_leaves || leaves > effective_max || !checked_add(nodes, 1, fragment_nodes) ||
        fragment_nodes > options_.max_search_nodes) continue;
    anchor_handle anchor{}; if (!atlas->prepare_anchor(id, anchor, err)) return false;
    staged[page.row_count++] = {id, anchor.source_parent(), anchor.source_edge(), node.source_id,
                               anchor.preorder_begin(), anchor.preorder_end(), nodes, leaves, fragment_nodes};
  }
  page.next_cursor = cursor; page.done = cursor == page.source_nodes; page.scan_ns = clock_ns() - started;
  if (page.row_count) memcpy(rows, staged, size_t(page.row_count) * sizeof(clade_row));
  result = page;
  // temporary's destructor retires its index before the caller receives these
  // copied values; no persistent inventory owner or borrowed row is published.
  return true;
}

bool workspace::retire_run(run_handle handle, error& err) noexcept {
  if (!valid_run(handle, err)) return false;
  // All admitted work has joined before any public workspace call returns.
  // Cleanup deliberately ignores a stopped external token and never snapshots
  // the private merger, including poisoned failed publication prefixes.
  auto* retired = run_; run_ = nullptr;
  if (run_generation_ != __UINT64_MAX__) ++run_generation_;
  retired->~run_owner(); memory_->deallocate(retired);
  return true;
}

}  // namespace ogi_phylo::larch3
