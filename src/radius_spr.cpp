#include <ogi_phylo/radius_spr_walk.hpp>
#include "radius_spr_internal.hpp"
#include "working_fitch_internal.hpp"
#include <ogi/sort.hpp>

namespace ogi_phylo {
namespace {
bool overlap(const void* a, uint64_t n, const void* b, uint64_t m) noexcept {
  if (!n || !m) return false;
  const auto x = reinterpret_cast<uintptr_t>(a), y = reinterpret_cast<uintptr_t>(b);
  return x <= y ? y - x < n : x - y < m;
}
bool record_span(const radius_spr_job& job, uint64_t& bytes, error& err) noexcept {
  return (checked_mul(job.candidate_capacity, sizeof(radius_spr_candidate), bytes) &&
          bytes <= __SIZE_MAX__ &&
          bytes <= __UINTPTR_MAX__ - reinterpret_cast<uintptr_t>(job.candidates)) ||
    fail(err, errc::overflow, job.id, "radius SPR candidate span overflow");
}
bool record_preflight(const radius_spr_job& job, error& err) noexcept {
  if(!radius_spr_detail::numeric_policy(job.algorithm,job.operation.scoring,err,job.id))return false;
  if (job.operation.scoring != working_fitch_scoring::full_tree &&
      job.operation.scoring != working_fitch_scoring::affected_ancestors)
    return fail(err, errc::invalid_graph, job.id, "invalid radius SPR scoring policy");
  if (!job.working || reinterpret_cast<uintptr_t>(job.working) % alignof(working_tree) ||
      !job.memory || reinterpret_cast<uintptr_t>(job.memory) % alignof(memory_budget) ||
      job.options.memory != job.memory || !job.options.workers || job.options.workers > 256 ||
      !job.algorithm.tile_sites || !job.operation.radius || !job.operation.pair_cap ||
      !job.candidates || reinterpret_cast<uintptr_t>(job.candidates) % alignof(radius_spr_candidate) ||
      job.operation.pair_cap > job.candidate_capacity ||
      (job.leaf_access != working_fitch_leaf_access::point &&
       job.leaf_access != working_fitch_leaf_access::stream) ||
      (job.status != sampling_job_status::pending && job.status != sampling_job_status::running))
    return fail(err, errc::invalid_graph, job.id, "radius SPR needs private owners and a bounded candidate span");
  uint64_t bytes{};
  if (!record_span(job, bytes, err)) return false;
  const void* known[]{&job, job.working, job.memory, job.candidates};
  const uint64_t sizes[]{sizeof(job), sizeof(working_tree), sizeof(memory_budget), bytes};
  for (size_t a = 0; a < 4; ++a) for (size_t b = 0; b < a; ++b)
    if (overlap(known[a], sizes[a], known[b], sizes[b]))
      return fail(err, errc::invalid_graph, job.id, "radius SPR known owners overlap");
  return true;
}
bool preflight(const radius_spr_job& job, error& err) noexcept {
  if (!record_preflight(job, err)) return false;
  if (!job.working->usable() || job.working->trial_pending() || !job.working->source() ||
      !job.working->source()->finalized || !job.working->source()->memory || !job.working->memory() ||
      job.memory == job.working->memory() || job.memory == job.working->source()->memory ||
      job.working->memory() == job.working->source()->memory)
    return fail(err, errc::invalid_graph, job.id, "radius SPR needs a usable nonpending private topology");
  if (job.working->live_node_count() > job.options.max_nodes ||
      job.working->live_edge_count() > job.options.max_edges)
    return fail(err, errc::resource_limit, job.id, "radius SPR input exceeds graph bounds");
  const void* borrowed[]{job.working->source(), job.working->source()->memory, job.working->memory()};
  const uint64_t borrowed_sizes[]{sizeof(graph), sizeof(memory_budget), sizeof(memory_budget)};
  uint64_t bytes{}; if (!record_span(job, bytes, err)) return false;
  const void* known[]{&job, job.working, job.memory, job.candidates};
  const uint64_t sizes[]{sizeof(job), sizeof(working_tree), sizeof(memory_budget), bytes};
  for (size_t a = 0; a < 3; ++a) for (size_t b = 0; b < 4; ++b)
    if (overlap(borrowed[a], borrowed_sizes[a], known[b], sizes[b]))
      return fail(err, errc::invalid_graph, job.id, "radius SPR records overlap borrowed owners");
  uint64_t nodes{}, edges{}, node_bound{}, edge_bound{};
  if (!checked_add(job.operation.pair_cap, 1, nodes) || !checked_mul(nodes, 4, edges) ||
      !checked_add(job.working->node_slots(), nodes, node_bound) ||
      !checked_add(job.working->edge_slots(), edges, edge_bound) ||
      node_bound > uint64_t(__INT64_MAX__) || edge_bound > uint64_t(__INT64_MAX__) ||
      node_bound > __SIZE_MAX__ / (2 * sizeof(uint64_t)))
    return fail(err, errc::overflow, job.id, "radius SPR all-pair stable history bound overflow");
  return true;
}

using radius_spr_detail::lateral_pair;
using radius_spr_detail::lateral_cursor;
struct phase_timer {
  uint64_t& elapsed;
  uint64_t start{clock_ns()};
  ~phase_timer() { elapsed += clock_ns() - start; }
};
struct observation {
  radius_spr_job& job;
  uint64_t allocations, copies, start{clock_ns()};
  ~observation() {
    auto& report = job.report;
    report.live_nodes = job.working->live_node_count(); report.live_edges = job.working->live_edge_count();
    report.node_slots = job.working->node_slots(); report.edge_slots = job.working->edge_slots();
    report.allocation_delta = job.memory->allocation_count() + job.working->memory()->allocation_count() - allocations;
    report.copy_delta = job.memory->tracked_copy_bytes() + job.working->memory()->tracked_copy_bytes() - copies;
    report.total_ns = clock_ns() - start;
  }
};
bool query(radius_spr_job& job, uint64_t& score, uint64_t& ua,
           working_fitch_detail::scan_index* index = nullptr,
           const spr_result* move = nullptr,
           const working_fitch_detail::scan_index::query_lane* lane = nullptr,ogi::stop_token cancellation={}) noexcept {
  if (job.working->live_node_count() > job.options.max_nodes ||
      job.working->live_edge_count() > job.options.max_edges)
    return fail(job.problem, errc::resource_limit, job.id, "radius SPR candidate exceeds query graph bounds");
  phase_timer timed{job.report.query_ns};
  ++job.report.query_count;
  if (lane && move)
    return lane->score_trial(*job.working, *move, job.algorithm,
                             job.report.index, score, ua, job.problem,cancellation);
  if (index && move)
    return index->score_trial(*job.working, *move, job.algorithm,
                              job.report.index, score, ua, job.problem,cancellation);
  working_fitch_metrics result{};
  const bool okay = score_working_tree(*job.working, *job.memory, job.algorithm,
                                       job.leaf_access, result, job.problem);
  if (okay) { score = result.score; ua = result.ua_score; }
  return okay;
}
} // namespace

bool radius_spr_detail::source_filter::prepare(const radius_spr_parallel_job& job,
    radius_spr_source_metrics& metrics,ogi::stop_token stop,error& err,bool retained) noexcept {
  metrics={};
  if(job.source_policy==radius_spr_source_policy::all_nodes)return true;
  const auto started=clock_ns();
  struct elapsed {radius_spr_source_metrics& value;uint64_t started;
    ~elapsed(){value.preparation_ns=clock_ns()-started;}} timed{metrics,started};
  const auto cancelled=[&]() noexcept {
    return fail(err,errc::unsupported,job.id,"SPR source condensation cancelled");
  };
  // Fresh SOURCE is compact. Retained mode uses restored MAIN topology and
  // the same frozen genome store; no slot-sized bitmap is allocated.
  const auto& source=*job.source;
  const auto* work=retained?job.logical_work:nullptr;
  const auto root=work?work->root():source.root;
  const auto real_root=work?work->tree_root():source.edges[source.outgoing[source.nodes[source.root].outgoing_begin]].child;
  const auto bound=work?work->node_slots():source.nodes.size();
  const auto genome=[&](uint64_t id) noexcept {return work?work->node_at(id).genome:source.nodes[id].genome;};
  for(uint64_t i=0;i<bound;++i){
    if(stop.stop_requested())return cancelled();
    if(i!=root&&i!=real_root&&(work?work->node_at(i).active&&!work->node_at(i).child_count:!source.nodes[i].outgoing_count))++metrics.leaf_sources;
  }
  if(metrics.leaf_sources>__SIZE_MAX__)
    return fail(err,errc::overflow,job.id,"SPR source descriptor count overflow");
  if(!leaves_.resize(size_t(metrics.leaf_sources),err))return false;
  metrics.workspace_bytes=uint64_t(leaves_.capacity())*sizeof(leaf);
  size_t position{};
  for(uint64_t parent=0;parent<bound;++parent){
    if(work&&!work->node_at(parent).active)continue;
    const auto count=work?work->node_at(parent).child_count:source.nodes[parent].outgoing_count;
    auto edge=work?work->node_at(parent).first_child:spr_no_id;
    for(uint64_t order=0;order<count;++order){
      if(stop.stop_requested())return cancelled();
      const auto dense=work?work->edge_at(edge).child:source.edges[source.outgoing[source.nodes[parent].outgoing_begin+order]].child;
      if(work)edge=work->edge_at(edge).next;
      if(dense==root||dense==real_root||(work?work->node_at(dense).child_count:source.nodes[dense].outgoing_count))continue;
      const auto handle=genome(dense);
      int compared{};
      if(!source.genome_storage.compare(handle,handle,compared,err))return false;
      leaves_[position++]={work?dense:job.logical_work?uint64_t(source.nodes[dense].source_id):dense,parent,order,
        source.genome_storage.fingerprint(handle),dense,false};
    }
  }
  error comparison_problem{};
  if(leaves_.size()>1)ogi::sort_in_place(leaves_.begin(),leaves_.end(),[&](const leaf& a,const leaf& b) noexcept {
    if(a.parent!=b.parent)return a.parent<b.parent;
    if(a.fingerprint!=b.fingerprint)return a.fingerprint<b.fingerprint;
    int order{};
    // Every handle was checked before sorting; SOURCE remains immutable.
    if(!source.genome_storage.compare(genome(a.dense),genome(b.dense),
        order,comparison_problem))return a.order<b.order;
    return order?order<0:a.order<b.order;
  });
  if(comparison_problem.code!=errc::none){err=comparison_problem;return false;}
  if(stop.stop_requested())return cancelled();
  for(size_t i=0;i<leaves_.size();++i){auto& current=leaves_[i];
    if(stop.stop_requested())return cancelled();
    if(i&&leaves_[i-1].parent==current.parent&&source.genome_storage.exact_equal(
        genome(leaves_[i-1].dense),genome(current.dense))){
      current.condensed=true;++metrics.condensed_sources;
    }
  }
  if(leaves_.size()>1)ogi::sort_in_place(leaves_.begin(),leaves_.end(),
    [](const leaf& a,const leaf& b) noexcept {return a.id<b.id;});
  if(stop.stop_requested())return cancelled();
  metrics.representative_sources=metrics.leaf_sources-metrics.condensed_sources;
  metrics.prepared=true;return true;
}
bool radius_spr_detail::source_filter::excluded(uint64_t id,size_t& position) const noexcept {
  while(position<leaves_.size()&&leaves_[position].id<id)++position;
  return position<leaves_.size()&&leaves_[position].id==id&&leaves_[position].condensed;
}
radius_spr_detail::lateral_cursor::lateral_cursor(const working_tree& tree,uint64_t radius,
    const source_filter* filter) noexcept
  :tree_{tree},bound_{tree.node_slots()},root_{tree.tree_root()},radius_{radius},filter_{filter} {}
uint64_t radius_spr_detail::lateral_cursor::parent(uint64_t node) const noexcept {
  return tree_.edge_at(tree_.node_at(node).parent_edge).parent;
}
void radius_spr_detail::lateral_cursor::advance_subtree() noexcept {
  if (depth_ < remaining_ && tree_.node_at(destination_).first_child != spr_no_id) {
    destination_ = tree_.edge_at(tree_.node_at(destination_).first_child).child;
    ++depth_; return;
  }
  while (destination_ != subtree_) {
    const auto& edge = tree_.edge_at(tree_.node_at(destination_).parent_edge);
    if (edge.next != spr_no_id) { destination_ = tree_.edge_at(edge.next).child; return; }
    destination_ = edge.parent; --depth_;
  }
  destination_ = spr_no_id;
}
bool radius_spr_detail::lateral_cursor::next(lateral_pair& out) noexcept {
  for (;;) {
    if (destination_ != spr_no_id) {
      out = {src_, destination_, lca_}; advance_subtree(); return true;
    }
    if (sibling_ != spr_no_id) {
      const auto& edge = tree_.edge_at(sibling_); sibling_ = edge.next;
      if (edge.child == previous_) continue;
      subtree_ = destination_ = edge.child; depth_ = 0; remaining_ = radius_ - ascent_;
      continue;
    }
    if (src_ != spr_no_id && lca_ != root_ && ascent_ < radius_) {
      previous_ = lca_; lca_ = parent(lca_); ++ascent_;
      sibling_ = tree_.node_at(lca_).first_child; continue;
    }
    src_ = spr_no_id;
    while (source_next_ < bound_) {
      const auto candidate = source_next_++;
      if (!tree_.node_at(candidate).active || candidate == tree_.root() || candidate == root_) continue;
      if(filter_&&filter_->excluded(candidate,leaf_next_))continue;
      src_ = candidate; previous_ = src_; lca_ = parent(src_); ascent_ = 1;
      sibling_ = tree_.node_at(lca_).first_child; break;
    }
    if (src_ == spr_no_id) return false;
  }
}

bool radius_spr_detail::replay(working_tree& working, uint64_t src, uint64_t dst, uint64_t id,
                               replay_result& out, error& problem, ogi::stop_token stop) noexcept {
  out = {};
  const auto stopped = [&]() noexcept {
    if (!stop.stop_requested()) return false;
    out.cancelled = true; out.status = sampling_job_status::cancelled;
    fail(problem, errc::unsupported, id, "radius SPR cancelled at a synchronous boundary");
    return true;
  };
  const auto rollback = [&](const spr_trial_token& token) noexcept {
    error failed{};
    if (working.rollback_trial(token, failed)) return true;
    problem = failed; out.status = sampling_job_status::failed; return false;
  };
  spr_trial_token token{};
  if (!working.begin_trial(src, dst, out.move, token, problem)) {
    out.status = sampling_job_status::failed; return false;
  }
  if (stopped()) { (void)rollback(token); return false; }
  bool valid{};
  { phase_timer validation{out.validation_ns}; valid = working.validate(problem); }
  if (!valid) {
    out.status = sampling_job_status::failed; (void)rollback(token); return false;
  }
  if (stopped()) { (void)rollback(token); return false; }
  if (!working.commit_trial(token, problem)) {
    out.status = sampling_job_status::failed;
    if (working.trial_pending()) (void)rollback(token);
    return false;
  }
  // No fallible operation or cancellation fence follows an accepted commit.
  out.committed = true; out.status = sampling_job_status::succeeded;
  return true;
}

namespace {
bool score_pair(radius_spr_job& job, radius_spr_candidate& record, uint64_t index,
                ogi::stop_token stop, working_fitch_detail::scan_index* baseline = nullptr,
                const working_fitch_detail::scan_index::query_lane* lane = nullptr,
                const graph* logical_coordinates = nullptr,bool reuse_scratch=false,
                const radius_spr_detail::part_capture* capture=nullptr) noexcept {
  auto& report = job.report; auto& working = *job.working;
  const auto stopped = [&]() noexcept {
    if (!stop.stop_requested()) return false;
    report.cancelled = true; job.status = sampling_job_status::cancelled;
    fail(job.problem, errc::unsupported, job.id, "radius SPR cancelled at a synchronous boundary");
    return true;
  };
  const auto rollback = [&](const spr_trial_token& token, radius_spr_candidate* record) noexcept {
    const auto start = clock_ns(); error failed{};
    const bool okay = reuse_scratch ? working.rollback_scratch_trial(token,failed)
                                    : working.rollback_trial(token, failed);
    if (record) {
      record->rollback_ns += clock_ns() - start;
      record->node_slots = working.node_slots(); record->edge_slots = working.edge_slots();
    }
    if (!okay) { job.problem = failed; job.status = sampling_job_status::failed; }
    return okay;
  };
  record.attempted = true;
  uint64_t src=record.src,dst=record.dst;
  if (logical_coordinates) {
    const auto physical = [&](uint64_t logical,uint64_t& dense) noexcept {
      const auto& nodes=logical_coordinates->nodes; uint64_t low{},high=nodes.size();
      while (low<high) {
        const auto middle=low+(high-low)/2; const auto id=nodes[middle].source_id;
        if (id<0 || uint64_t(id)<logical) low=middle+1; else high=middle;
      }
      if (low==nodes.size() || nodes[low].source_id<0 || uint64_t(nodes[low].source_id)!=logical)
        return fail(job.problem,errc::invalid_graph,logical,"mapped radius SPR coordinate is absent from SOURCE");
      dense=low; return true;
    };
    if (!physical(record.src,src) || !physical(record.dst,dst)) {
      record.problem=job.problem.code; record.problem_offset=job.problem.offset; return false;
    }
  }
  spr_trial_token token{}; spr_result move{};
  const auto start = clock_ns();
  const bool applied = working.begin_trial(src, dst, move, token, job.problem);
  record.proposal_ns = clock_ns() - start;
  if (!applied) {
    // begin_trial's invalid-graph offsets identify a node in its own WORK.
    // Preserve the original coordinate domain even for binary no-op records.
    if (logical_coordinates && job.problem.code==errc::invalid_graph &&
        job.problem.offset<logical_coordinates->nodes.size())
      job.problem.offset=uint64_t(logical_coordinates->nodes[job.problem.offset].source_id);
    record.problem = job.problem.code; record.problem_offset = job.problem.offset;
    record.node_slots = working.node_slots(); record.edge_slots = working.edge_slots();
    if (job.problem.code != errc::invalid_graph) return false;
    ++report.invalid_pairs; job.problem = {}; return true;
  }
  record.valid = true;
  if (stopped()) {
    const bool resolved = rollback(token, &record);
    record.problem = job.problem.code; record.problem_offset = job.problem.offset;
    (void)resolved; return false;
  }
  bool scored{};
  {
    phase_timer timed{record.score_ns};
    scored = query(job, record.score, record.ua_score, baseline, &move, lane,stop);
  }
  if(!scored&&stop.stop_requested())(void)stopped();
  record.scored = scored;
  // A completed objective is paid even if compact endpoint ownership fails.
  // Keep the legacy path literal when no enrichment capture was requested.
  bool captured=true;
  if(scored&&capture){
    ++report.scored_pairs;
    captured=capture->capture(capture->context,working,move,record,report,job.problem);
  }
  const bool resolved = rollback(token, &record);
  if (!scored || !resolved || !captured) {
    record.problem = job.problem.code; record.problem_offset = job.problem.offset; return false;
  }
  if(!capture)++report.scored_pairs;
  if (record.score < report.baseline_score) ++report.improving;
  else if (record.score == report.baseline_score) ++report.ties;
  else ++report.worse;
  if (record.score < report.best_score ||
      (record.score == report.best_score && report.best_index != spr_no_id &&
       (record.src < report.src || (record.src == report.src && record.dst < report.dst)))) {
    report.best_score = record.score; report.best_ua_score = record.ua_score;
    report.best_index = index; report.src = record.src; report.dst = record.dst; report.lca = record.lca;
  }
  return true;
}
} // namespace

static bool run_radius_spr_impl(radius_spr_job& job, ogi::stop_token stop,
                               bool commit_best,const radius_spr_detail::part_capture* capture=nullptr,
                               working_fitch_detail::scan_index* retained=nullptr) noexcept {
  const auto started = clock_ns();
  error problem{};
  if (!preflight(job, problem)) {
    job.problem = problem; job.status = sampling_job_status::failed; job.report = {};
    job.report.total_ns = clock_ns() - started; return false;
  }
  job.report = {}; job.problem = {}; job.status = sampling_job_status::running;
  for (uint64_t i = 0; i < job.operation.pair_cap; ++i) job.candidates[i] = {};
  observation observed{job, job.memory->allocation_count() + job.working->memory()->allocation_count(),
                        job.memory->tracked_copy_bytes() + job.working->memory()->tracked_copy_bytes(), started};
  working_fitch_detail::scan_index scoring_index{*job.memory};
  working_fitch_detail::scan_index::query_lane serial_lane{};
  auto* baseline = job.operation.scoring == working_fitch_scoring::affected_ancestors ? (retained?retained:&scoring_index) : nullptr;
  auto& report = job.report; auto& working = *job.working;
  report.attempted = true;
  report.initial_nodes = working.live_node_count(); report.initial_edges = working.live_edge_count();
  report.initial_node_slots = working.node_slots(); report.initial_edge_slots = working.edge_slots();
  const auto stopped = [&]() noexcept {
    if (!stop.stop_requested()) return false;
    report.cancelled = true; job.status = sampling_job_status::cancelled;
    fail(job.problem, errc::unsupported, job.id, "radius SPR cancelled at a synchronous boundary");
    return true;
  };
  const bool okay = [&]() noexcept {
    if (stopped()) return false;
    {
      phase_timer initial{report.baseline_ns};
      if (baseline) {
        phase_timer timed{report.query_ns};
        ++report.query_count;
        const bool prepared=retained?retained->baseline(working,job.algorithm,job.leaf_access,report.index,job.problem,stop):
          scoring_index.prepare(working, job.algorithm, job.leaf_access, report.index, job.problem,nullptr,stop);
        if (!prepared) {
          if(stop.stop_requested())(void)stopped();
          return false;
        }
        report.baseline_score = baseline->baseline_score();
        report.baseline_ua_score = baseline->baseline_ua_score();
        if(job.algorithm.trial_scoring==fitch_trial_scoring::sparse&&job.algorithm.source_removal_reuse&&
           !baseline->bind_lane(working,*job.memory,serial_lane,job.problem))return false;
      } else if (!query(job, report.baseline_score, report.baseline_ua_score)) return false;
    }
    report.baseline_scored = true;
    report.score = report.best_score = report.baseline_score;
    report.ua_score = report.best_ua_score = report.baseline_ua_score;
    {
      phase_timer scan{report.scan_ns};
      lateral_cursor cursor{working, job.operation.radius};
      lateral_pair pair{};
      for (;;) {
        if (stopped()) return false;
        if (!cursor.next(pair)) break;
        if(capture&&!capture->eligible(capture->context,pair))continue;
        if (report.pairs == job.operation.pair_cap) {
          report.incomplete = true;
          return fail(job.problem, errc::resource_limit, report.pairs,
                      "radius SPR pair cap leaves an incomplete neighborhood");
        }
        const auto index = report.pairs++;
        auto& record = job.candidates[index];
        record.src = pair.src; record.dst = pair.dst; record.lca = pair.lca; record.attempted = true;
        const auto* lane=job.algorithm.trial_scoring==fitch_trial_scoring::sparse&&job.algorithm.source_removal_reuse&&baseline?
          &serial_lane:nullptr;
        if (!score_pair(job, record, index, stop, baseline,lane,nullptr,retained!=nullptr,capture)) return false;
      }
    }
    // Every trial has rolled back. No cached baseline state survives an
    // accepted replay, and release itself has no failure/stop boundary.
    serial_lane.retire_binding();
    if (baseline&&!retained) scoring_index.release();
    report.complete = true;
    if (stopped()) return false;
    if (!commit_best) return true;
    if (report.best_index == spr_no_id) return true;
    report.selected = true;
    phase_timer replay{report.replay_ns};
    radius_spr_detail::replay_result result{};
    const bool committed = radius_spr_detail::replay(working, report.src, report.dst, job.id,
                                                     result, job.problem, stop);
    report.move = result.move; report.validation_ns += result.validation_ns;
    report.cancelled = report.cancelled || result.cancelled;
    if (!committed) { job.status = result.status; return false; }
    // No fallible operation or cancellation fence follows an accepted commit.
    report.committed = true; report.score = report.best_score; report.ua_score = report.best_ua_score;
    return true;
  }();
  if (okay) job.status = sampling_job_status::succeeded;
  else if (job.status != sampling_job_status::cancelled) job.status = sampling_job_status::failed;
  return okay;
}

bool run_radius_spr(radius_spr_job& job, ogi::stop_token stop) noexcept {
  return run_radius_spr_impl(job, stop, true);
}
bool radius_spr_detail::run_scan(radius_spr_job& job, ogi::stop_token stop,const part_capture* capture,
    working_fitch_detail::scan_index* retained) noexcept {
  return run_radius_spr_impl(job, stop, false,capture,retained);
}

bool radius_spr_detail::query_baseline(radius_spr_job& job, ogi::stop_token stop,
    working_fitch_detail::scan_index* index,const working_fitch_detail::support_row_plan* plan) noexcept {
  const bool indexed = job.operation.scoring == working_fitch_scoring::affected_ancestors;
  if ((indexed && !index) || (!indexed &&
      (job.operation.scoring != working_fitch_scoring::full_tree || index || plan))) {
    job.status = sampling_job_status::failed;
    return fail(job.problem,errc::invalid_graph,job.id,"parallel radius SPR needs matching baseline scoring storage");
  }
  job.report.attempted = true;
  if (stop.stop_requested()) {
    job.report.cancelled = true; job.status = sampling_job_status::cancelled;
    return fail(job.problem,errc::unsupported,job.id,"parallel radius SPR cancelled before baseline query");
  }
  phase_timer timed{job.report.baseline_ns};
  if (index) {
    phase_timer queried{job.report.query_ns};
    ++job.report.query_count;
    const bool prepared=plan?index->prepare(*job.working,job.algorithm,job.leaf_access,job.report.index,job.problem,plan,stop):
      index->baseline(*job.working,job.algorithm,job.leaf_access,job.report.index,job.problem,stop);
    if(!prepared){job.report.cancelled|=stop.stop_requested();return false;}
    job.report.baseline_score = index->baseline_score();
    job.report.baseline_ua_score = index->baseline_ua_score();
  } else if (!query(job,job.report.baseline_score,job.report.baseline_ua_score)) return false;
  job.report.baseline_scored = true;
  return true;
}
namespace {
bool enumerate_pairs(radius_spr_job& job,ogi::stop_token stop,const working_tree* logical,bool store,
    const radius_spr_detail::source_filter* filter) noexcept {
  phase_timer timed{job.report.scan_ns};
  lateral_cursor cursor{logical ? *logical : *job.working,job.operation.radius,filter}; lateral_pair pair{};
  for (;;) {
    if (stop.stop_requested()) {
      job.report.cancelled = true; job.status = sampling_job_status::cancelled;
      return fail(job.problem,errc::unsupported,job.id,"parallel radius SPR cancelled during enumeration");
    }
    if (!cursor.next(pair)) return true;
    if (job.report.pairs == job.operation.pair_cap) {
      job.report.incomplete = true;
      return fail(job.problem,errc::resource_limit,job.report.pairs,
                  "parallel radius SPR pair cap leaves an incomplete neighborhood");
    }
    if(store){auto& record=job.candidates[job.report.pairs];
      record.src=pair.src;record.dst=pair.dst;record.lca=pair.lca;}
    ++job.report.pairs;
  }
}
} // namespace
bool radius_spr_detail::enumerate_pairs(radius_spr_job& job,ogi::stop_token stop,const working_tree* logical,
    const source_filter* filter) noexcept {
  return ::ogi_phylo::enumerate_pairs(job,stop,logical,true,filter);
}
bool radius_spr_detail::count_pairs(radius_spr_job& job,ogi::stop_token stop,const working_tree* logical,
    const source_filter* filter) noexcept {
  return ::ogi_phylo::enumerate_pairs(job,stop,logical,false,filter);
}
bool radius_spr_detail::score_range(radius_spr_job& job, uint64_t begin, uint64_t end,
    ogi::stop_token stop,const working_fitch_detail::scan_index::query_lane* lane,
    const graph* logical_coordinates,bool reuse_scratch,uint64_t candidate_base) noexcept {
  const bool indexed = job.operation.scoring == working_fitch_scoring::affected_ancestors;
  if ((indexed && !lane) || (!indexed &&
      (job.operation.scoring != working_fitch_scoring::full_tree || lane))) {
    job.status = sampling_job_status::failed;
    return fail(job.problem,errc::invalid_graph,job.id,"parallel radius SPR needs a matching query binding");
  }
  const auto started = clock_ns();
  observation observed{job,job.memory->allocation_count()+job.working->memory()->allocation_count(),
    job.memory->tracked_copy_bytes()+job.working->memory()->tracked_copy_bytes(),started};
  auto& report = job.report; report.attempted = true;
  report.initial_nodes = job.working->live_node_count(); report.initial_edges = job.working->live_edge_count();
  report.initial_node_slots = job.working->node_slots(); report.initial_edge_slots = job.working->edge_slots();
  report.best_score = report.score = report.baseline_score;
  report.best_ua_score = report.ua_score = report.baseline_ua_score;
  job.status = sampling_job_status::running;
  const bool succeeded = [&]() noexcept {
    phase_timer timed{report.scan_ns};
    for (auto i = begin; i < end; ++i) {
      if (stop.stop_requested()) {
        report.cancelled = true; job.status = sampling_job_status::cancelled;
        return fail(job.problem,errc::unsupported,job.id,"parallel radius SPR cancelled before candidate");
      }
      ++report.pairs;
      if (!score_pair(job,job.candidates[size_t(i-candidate_base)],i,stop,nullptr,lane,logical_coordinates,reuse_scratch)) return false;
    }
    report.complete = true; return true;
  }();
  if (succeeded) job.status = sampling_job_status::succeeded;
  else if (job.status != sampling_job_status::cancelled) job.status = sampling_job_status::failed;
  return succeeded;
}

bool radius_spr_detail::check_jobs(radius_spr_job* jobs, size_t count,
                                   memory_budget* controller, uint64_t aggregate,
                                   uint64_t& admission, error& err) noexcept {
  uint64_t span{};
  if (!controller || reinterpret_cast<uintptr_t>(controller) % alignof(memory_budget) ||
      !jobs || !count || reinterpret_cast<uintptr_t>(jobs) % alignof(radius_spr_job) ||
      !checked_mul(count, sizeof(radius_spr_job), span) || span > __SIZE_MAX__ ||
      span > __UINTPTR_MAX__ - reinterpret_cast<uintptr_t>(jobs))
    return fail(err, errc::invalid_graph, 0, "invalid radius SPR batch records/controller");
  if (overlap(jobs, span, controller, sizeof(memory_budget)))
    return fail(err, errc::invalid_graph, 0, "radius SPR records overlap controller");
  for (size_t i = 0; i < count; ++i) {
    if (jobs[i].status != sampling_job_status::pending || !record_preflight(jobs[i], err)) {
      if (jobs[i].status != sampling_job_status::pending)
        fail(err, errc::invalid_graph, i, "radius SPR batch records must be pending");
      return false;
    }
    for (size_t k = 0; k < i; ++k) if (jobs[i].id == jobs[k].id)
      return fail(err, errc::invalid_graph, i, "radius SPR logical identities repeat");
  }
  // Reject aliases into ANY record/known writable owner before interpreting a
  // working pointer. An aligned pointer to a sibling job is not a working_tree.
  for (size_t i = 0; i < count; ++i) {
    const auto& job = jobs[i]; uint64_t bytes{};
    if (!record_span(job, bytes, err)) return false;
    const void* values[]{job.working, job.memory, job.candidates};
    const uint64_t sizes[]{sizeof(working_tree), sizeof(memory_budget), bytes};
    for (size_t a = 0; a < 3; ++a) {
      if (overlap(values[a], sizes[a], jobs, span) ||
          overlap(values[a], sizes[a], controller, sizeof(memory_budget)))
        return fail(err, errc::invalid_graph, i, "radius SPR known owners overlap records/controller");
      for (size_t k = 0; k < count; ++k) {
        const auto& other = jobs[k]; uint64_t other_bytes{};
        if (!record_span(other, other_bytes, err)) return false;
        const void* others[]{other.working, other.memory, other.candidates};
        const uint64_t widths[]{sizeof(working_tree), sizeof(memory_budget), other_bytes};
        for (size_t b = 0; b < 3; ++b)
          if ((i != k || a != b) && overlap(values[a], sizes[a], others[b], widths[b]))
            return fail(err, errc::invalid_graph, i, "radius SPR known writable owners overlap");
      }
    }
  }
  for (size_t i = 0; i < count; ++i) if (!preflight(jobs[i], err)) return false;
  admission = controller->current();
  for (size_t i = 0; i < count; ++i) {
    const auto& job = jobs[i]; const auto* source = job.working->source();
    auto* working_memory = job.working->memory();
    uint64_t bytes{}; if (!record_span(job, bytes, err)) return false;
    const void* writable[]{job.working, job.memory, job.candidates, working_memory};
    const uint64_t sizes[]{sizeof(working_tree), sizeof(memory_budget), bytes, sizeof(memory_budget)};
    const void* borrowed[]{source, source->memory};
    const uint64_t borrowed_sizes[]{sizeof(graph), sizeof(memory_budget)};
    for (size_t a = 0; a < 4; ++a) {
      if (overlap(writable[a], sizes[a], jobs, span) ||
          overlap(writable[a], sizes[a], controller, sizeof(memory_budget)))
        return fail(err, errc::invalid_graph, i, "radius SPR writable owners overlap records/controller");
      for (size_t k = 0; k < count; ++k) {
        const auto& other = jobs[k]; uint64_t other_bytes{};
        if (!record_span(other, other_bytes, err)) return false;
        const void* others[]{other.working, other.memory, other.candidates, other.working->memory()};
        const uint64_t widths[]{sizeof(working_tree), sizeof(memory_budget), other_bytes, sizeof(memory_budget)};
        for (size_t b = 0; b < 4; ++b)
          if ((i != k || a != b) && overlap(writable[a], sizes[a], others[b], widths[b]))
            return fail(err, errc::invalid_graph, i, "radius SPR jobs share writable owners");
        for (size_t b = 0; b < 2; ++b) {
          const void* input = b ? static_cast<const void*>(other.working->source()->memory) : other.working->source();
          if (overlap(writable[a], sizes[a], input, borrowed_sizes[b]))
            return fail(err, errc::invalid_graph, i, "radius SPR writable storage overlaps borrowed source");
        }
      }
    }
    for (size_t a = 0; a < 2; ++a)
      if (overlap(borrowed[a], borrowed_sizes[a], jobs, span) ||
          overlap(borrowed[a], borrowed_sizes[a], controller, sizeof(memory_budget)))
        return fail(err, errc::invalid_graph, i, "radius SPR input owners overlap records/controller");
    bool first_source = true;
    for (size_t k = 0; k < i; ++k)
      if (jobs[k].working->source()->memory == source->memory) first_source = false;
    if ((first_source && !checked_add(admission, source->memory->current(), admission)) ||
        !checked_add(admission, working_memory->limit(), admission) ||
        !checked_add(admission, job.memory->limit(), admission))
      return fail(err, errc::overflow, i, "radius SPR aggregate reservation overflow");
  }
  return admission <= aggregate ||
    fail(err, errc::resource_limit, 0, "radius SPR aggregate reservation exceeded");
}
bool radius_spr_walk_detail::history_trials(radius_spr_walk_job& job,radius_spr_walk_step& step,
    ogi::stop_token stop) noexcept {
  auto& working=*job.working;auto& scan=step.scan;const auto started=clock_ns();
  struct history_observation{radius_spr_walk_step& step;working_tree& working;uint64_t started;
    ~history_observation(){step.history_ns=clock_ns()-started;step.scan.live_nodes=working.live_node_count();
      step.scan.live_edges=working.live_edge_count();step.scan.node_slots=working.node_slots();step.scan.edge_slots=working.edge_slots();}
  } observed{step,working,started};
  for(uint64_t i=0;i<scan.pairs;++i){
    if(stop.stop_requested()){step.cancelled=scan.cancelled=true;scan.complete=false;job.status=sampling_job_status::cancelled;
      return fail(job.problem,errc::unsupported,job.id,"parallel walk cancelled before MAIN history trial");}
    auto& record=job.candidates[i];const bool expected=record.valid;
    const auto expected_problem=record.problem;const auto expected_offset=record.problem_offset;
    spr_trial_token token{};spr_result move{};error problem{};
    record.attempted=true;record.rollback_ns=0;++step.history_attempted;
    const auto begin=clock_ns();const bool applied=working.begin_trial(record.src,record.dst,move,token,problem);
    record.proposal_ns=clock_ns()-begin;record.valid=applied;
    if(applied){const auto rollback=clock_ns();const bool resolved=working.rollback_trial(token,problem);record.rollback_ns=clock_ns()-rollback;
      record.node_slots=working.node_slots();record.edge_slots=working.edge_slots();
      if(!resolved){record.problem=problem.code;record.problem_offset=problem.offset;job.problem=problem;scan.complete=false;job.status=sampling_job_status::failed;return false;}
      if(!expected||!record.scored){scan.complete=false;job.status=sampling_job_status::failed;
        return fail(job.problem,errc::invalid_graph,i,"mapped walk candidate differs from restored MAIN validity");}
    }else{
      record.node_slots=working.node_slots();record.edge_slots=working.edge_slots();record.problem=problem.code;record.problem_offset=problem.offset;
      if(problem.code!=errc::invalid_graph){job.problem=problem;scan.complete=false;job.status=sampling_job_status::failed;return false;}
      if(expected||problem.code!=expected_problem||problem.offset!=expected_offset){scan.complete=false;job.status=sampling_job_status::failed;
        return fail(job.problem,errc::invalid_graph,i,"mapped walk invalid candidate differs from restored MAIN");}
    }
    ++step.history_completed;
  }
  step.history_complete=true;return true;
}

} // namespace ogi_phylo
