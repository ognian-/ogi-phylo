#include <ogi/magic/cstddef.hpp>
#include <ogi_phylo/radius_spr_collect.hpp>
#include <ogi_phylo/sampling_spr.hpp>
#include <ogi/ranges.hpp>
#include <ogi/sort.hpp>
#include "radius_spr_internal.hpp"

namespace ogi_phylo {
namespace {
bool overlap(const void* a, uint64_t n, const void* b, uint64_t m) noexcept {
  if (!n || !m) return false;
  const auto x = reinterpret_cast<uintptr_t>(a), y = reinterpret_cast<uintptr_t>(b);
  return x <= y ? y - x < n : x - y < m;
}
bool fits(const void* p, uint64_t bytes) noexcept {
  return bytes <= __UINTPTR_MAX__ - reinterpret_cast<uintptr_t>(p);
}
bool spans(const radius_spr_collect_job& job, uint64_t& candidates,
           uint64_t& ranks, error& err) noexcept {
  uint64_t combined{};
  return (checked_mul(job.candidate_capacity, sizeof(radius_spr_candidate), candidates) &&
          checked_mul(job.rank_capacity, sizeof(radius_spr_rank), ranks) &&
          checked_add(candidates, ranks, combined) && combined <= __SIZE_MAX__ &&
          fits(job.candidates, candidates) && fits(job.ranks, ranks)) ||
    fail(err, errc::overflow, job.id, "radius collect candidate/rank spans overflow");
}
bool records(const radius_spr_collect_job& job, bool batch, error& err) noexcept {
  if(!radius_spr_detail::numeric_policy(job.algorithm,job.operation.scoring,err,job.id))return false;
  if (job.operation.scoring != working_fitch_scoring::full_tree &&
      job.operation.scoring != working_fitch_scoring::affected_ancestors)
    return fail(err, errc::invalid_graph, job.id, "invalid radius collect scoring policy");
  if (job.operation.mode != radius_spr_collect_mode::ranked &&
      job.operation.mode != radius_spr_collect_mode::all_profitable)
    return fail(err, errc::invalid_graph, job.id, "invalid radius collect mode");
  const bool all = job.operation.mode == radius_spr_collect_mode::all_profitable;
  if (all && (job.operation.max_moves ||
      job.operation.acceptance != radius_spr_collect_acceptance::strict_profitable))
    return fail(err, errc::invalid_graph, job.id, "ALL radius collect requires max moves0 and strict acceptance");
  if (job.operation.acceptance != radius_spr_collect_acceptance::strict_profitable &&
      job.operation.acceptance != radius_spr_collect_acceptance::nonworsening)
    return fail(err, errc::invalid_graph, job.id, "invalid radius collect acceptance policy");
  if (!job.working || reinterpret_cast<uintptr_t>(job.working) % alignof(working_tree) ||
      !fits(job.working, sizeof(working_tree)) ||
      !job.memory || reinterpret_cast<uintptr_t>(job.memory) % alignof(memory_budget) ||
      !fits(job.memory, sizeof(memory_budget)) || job.options.memory != job.memory ||
      !job.options.workers || job.options.workers > 256 || !job.algorithm.tile_sites ||
      !job.operation.radius || !job.operation.pair_cap ||
      (!all && (!job.operation.max_moves || job.operation.max_moves > radius_spr_rank_capacity)) ||
      !job.candidates || reinterpret_cast<uintptr_t>(job.candidates) % alignof(radius_spr_candidate) ||
      !job.ranks || reinterpret_cast<uintptr_t>(job.ranks) % alignof(radius_spr_rank) ||
      job.candidate_capacity < job.operation.pair_cap ||
      job.rank_capacity < (all ? job.operation.pair_cap : job.operation.max_moves) ||
      (job.leaf_access != working_fitch_leaf_access::point &&
       job.leaf_access != working_fitch_leaf_access::stream) ||
      (job.status != sampling_job_status::pending &&
       (batch || job.status != sampling_job_status::running)))
    return fail(err, errc::invalid_graph, job.id, "radius collect needs private owners and bounded records");
  uint64_t candidates{}, ranks{};
  return spans(job, candidates, ranks, err);
}
bool preflight(radius_spr_collect_job* jobs, size_t count, memory_budget* controller,
               bool batch, uint64_t aggregate, uint64_t& admission, error& err) noexcept {
  uint64_t job_bytes{};
  if (!jobs || !count || reinterpret_cast<uintptr_t>(jobs) % alignof(radius_spr_collect_job) ||
      !checked_mul(count, sizeof(radius_spr_collect_job), job_bytes) || job_bytes > __SIZE_MAX__ ||
      !fits(jobs, job_bytes) || (batch && (!controller ||
        reinterpret_cast<uintptr_t>(controller) % alignof(memory_budget) ||
        !fits(controller, sizeof(memory_budget)))))
    return fail(err, errc::invalid_graph, 0, "invalid radius collect records/controller");
  if (controller && overlap(jobs, job_bytes, controller, sizeof(memory_budget)))
    return fail(err, errc::invalid_graph, 0, "radius collect records overlap controller");
  for (size_t i = 0; i < count; ++i) {
    if (!records(jobs[i], batch, err)) return false;
    for (size_t k = 0; k < i; ++k) if (jobs[i].id == jobs[k].id)
      return fail(err, errc::invalid_graph, i, "radius collect logical identities repeat");
  }
  // Reject ALL raw known aliases before interpreting ANY working pointer.
  for (size_t i = 0; i < count; ++i) {
    const auto& job = jobs[i]; uint64_t candidates{}, ranks{};
    if (!spans(job, candidates, ranks, err)) return false;
    const void* values[]{job.working, job.memory, job.candidates, job.ranks};
    const uint64_t sizes[]{sizeof(working_tree), sizeof(memory_budget), candidates, ranks};
    for (size_t a = 0; a < 4; ++a) {
      if (overlap(values[a], sizes[a], jobs, job_bytes) ||
          (controller && overlap(values[a], sizes[a], controller, sizeof(memory_budget))))
        return fail(err, errc::invalid_graph, i, "radius collect storage overlaps records/controller");
      for (size_t k = 0; k < count; ++k) {
        const auto& other = jobs[k]; uint64_t other_candidates{}, other_ranks{};
        if (!spans(other, other_candidates, other_ranks, err)) return false;
        const void* others[]{other.working, other.memory, other.candidates, other.ranks};
        const uint64_t widths[]{sizeof(working_tree), sizeof(memory_budget), other_candidates, other_ranks};
        for (size_t b = 0; b < 4; ++b)
          if ((i != k || a != b) && overlap(values[a], sizes[a], others[b], widths[b]))
            return fail(err, errc::invalid_graph, i, "radius collect writable owners/spans overlap");
      }
    }
  }
  for (size_t i = 0; i < count; ++i) {
    const auto& working = *jobs[i].working;
    if (!working.usable() || working.trial_pending() || !working.source() || !working.memory() ||
        reinterpret_cast<uintptr_t>(working.source()) % alignof(graph) ||
        reinterpret_cast<uintptr_t>(working.memory()) % alignof(memory_budget) ||
        !fits(working.source(), sizeof(graph)) || !fits(working.memory(), sizeof(memory_budget)))
      return fail(err, errc::invalid_graph, i, "radius collect needs a usable nonpending private topology");
  }
  // Derived source/work descriptors also remain raw until their aliases with
  // every caller span are rejected. Frozen sources may be shared across jobs.
  for (size_t i = 0; i < count; ++i) {
    const auto* source = jobs[i].working->source(); auto* work = jobs[i].working->memory();
    const void* derived[]{source, work}; const uint64_t widths[]{sizeof(graph), sizeof(memory_budget)};
    for (size_t a = 0; a < 2; ++a) {
      if (overlap(derived[a], widths[a], jobs, job_bytes) ||
          (controller && overlap(derived[a], widths[a], controller, sizeof(memory_budget))))
        return fail(err, errc::invalid_graph, i, "radius collect derived owners overlap records/controller");
      for (size_t k = 0; k < count; ++k) {
        const auto& other = jobs[k]; uint64_t candidates{}, ranks{};
        if (!spans(other, candidates, ranks, err)) return false;
        const void* known[]{other.working, other.memory, other.candidates, other.ranks};
        const uint64_t sizes[]{sizeof(working_tree), sizeof(memory_budget), candidates, ranks};
        for (size_t b = 0; b < 4; ++b)
          if (overlap(derived[a], widths[a], known[b], sizes[b]))
            return fail(err, errc::invalid_graph, i, "radius collect derived owners overlap writable storage");
        if ((a == 0 || i != k) && overlap(derived[a], widths[a], other.working->memory(), sizeof(memory_budget)))
          return fail(err, errc::invalid_graph, i, "radius collect private working budgets overlap");
        if (a == 1 && overlap(work, sizeof(memory_budget), other.working->source(), sizeof(graph)))
          return fail(err, errc::invalid_graph, i, "radius collect working budget overlaps borrowed source");
      }
    }
  }
  for (size_t i = 0; i < count; ++i) {
    const auto* source = jobs[i].working->source();
    if (!source->finalized || !source->memory ||
        reinterpret_cast<uintptr_t>(source->memory) % alignof(memory_budget) ||
        !fits(source->memory, sizeof(memory_budget)))
      return fail(err, errc::invalid_graph, i, "radius collect source is not frozen/budgeted");
  }
  for (size_t i = 0; i < count; ++i) {
    const auto* memory = jobs[i].working->source()->memory;
    if (overlap(memory, sizeof(memory_budget), jobs, job_bytes) ||
        (controller && overlap(memory, sizeof(memory_budget), controller, sizeof(memory_budget))))
      return fail(err, errc::invalid_graph, i, "radius collect source budget overlaps records/controller");
    for (size_t k = 0; k < count; ++k) {
      const auto& other = jobs[k]; uint64_t candidates{}, ranks{};
      if (!spans(other, candidates, ranks, err)) return false;
      const void* known[]{other.working, other.memory, other.candidates, other.ranks,
                          other.working->memory(), other.working->source()};
      const uint64_t sizes[]{sizeof(working_tree), sizeof(memory_budget), candidates, ranks,
                             sizeof(memory_budget), sizeof(graph)};
      for (size_t a = 0; a < 6; ++a)
        if (overlap(memory, sizeof(memory_budget), known[a], sizes[a]))
          return fail(err, errc::invalid_graph, i, "radius collect source budget overlaps private storage");
    }
  }
  admission = controller ? controller->current() : 0;
  for (size_t i = 0; i < count; ++i) {
    const auto& job = jobs[i]; const auto& working = *job.working;
    if (working.live_node_count() > job.options.max_nodes || working.live_edge_count() > job.options.max_edges)
      return fail(err, errc::resource_limit, i, "radius collect input exceeds graph bounds");
    uint64_t nodes{}, edges{}, node_bound{}, edge_bound{};
    const auto replays = job.operation.mode == radius_spr_collect_mode::all_profitable
      ? job.operation.pair_cap : job.operation.max_moves;
    if (!checked_add(job.operation.pair_cap, replays, nodes) || !checked_mul(nodes, 4, edges) ||
        !checked_add(working.node_slots(), nodes, node_bound) ||
        !checked_add(working.edge_slots(), edges, edge_bound) ||
        node_bound > uint64_t(__INT64_MAX__) || edge_bound > uint64_t(__INT64_MAX__) ||
        node_bound > __SIZE_MAX__ / sizeof(spr_node) || node_bound > __SIZE_MAX__ / (2 * sizeof(uint64_t)) ||
        edge_bound > __SIZE_MAX__ / sizeof(spr_edge))
      return fail(err, errc::overflow, i, "radius collect scan/rank stable history bound overflow");
    if (controller) {
      bool first_source = true;
      for (size_t k = 0; k < i; ++k)
        if (jobs[k].working->source()->memory == working.source()->memory) first_source = false;
      if ((first_source && !checked_add(admission, working.source()->memory->current(), admission)) ||
          !checked_add(admission, working.memory()->limit(), admission) ||
          !checked_add(admission, job.memory->limit(), admission))
        return fail(err, errc::overflow, i, "radius collect aggregate reservation overflow");
    }
  }
  return !controller || admission <= aggregate ||
    fail(err, errc::resource_limit, 0, "radius collect aggregate reservation exceeded");
}
void copy_scan(radius_spr_collect_report& out, const radius_spr_report& scan) noexcept {
  out.attempted = scan.attempted; out.baseline_scored = scan.baseline_scored;
  out.complete = scan.complete; out.incomplete = scan.incomplete; out.cancelled = scan.cancelled;
  out.baseline_score = scan.baseline_score; out.baseline_ua_score = scan.baseline_ua_score;
  out.pairs = scan.pairs; out.invalid_pairs = scan.invalid_pairs; out.scored_pairs = scan.scored_pairs;
  out.profitable_pairs = scan.improving; out.ties = scan.ties; out.worse = scan.worse;
  out.query_count = scan.query_count;
  out.initial_nodes = scan.initial_nodes; out.initial_edges = scan.initial_edges;
  out.initial_node_slots = scan.initial_node_slots; out.initial_edge_slots = scan.initial_edge_slots;
  out.live_nodes = scan.live_nodes; out.live_edges = scan.live_edges;
  out.node_slots = scan.node_slots; out.edge_slots = scan.edge_slots;
  out.baseline_ns = scan.baseline_ns; out.scan_ns = scan.scan_ns; out.query_ns = scan.query_ns;
  out.allocation_delta = scan.allocation_delta; out.copy_delta = scan.copy_delta;
  out.index = scan.index;
}
bool less(const radius_spr_rank& a, const radius_spr_rank& b) noexcept {
  return a.score < b.score || (a.score == b.score &&
    (a.src < b.src || (a.src == b.src && a.dst < b.dst)));
}

bool publish_all(radius_spr_collect_job& job, ogi::stop_token stop) noexcept {
  const auto ranking = clock_ns(); uint64_t selected{};
  for (uint64_t i = 0; i < job.report.pairs; ++i) {
    if (stop.stop_requested()) {
      job.report.rank_ns = clock_ns() - ranking;
      job.report.cancelled = true; job.status = sampling_job_status::cancelled;
      return fail(job.problem, errc::unsupported, job.id, "radius collect cancelled before rank publication");
    }
    const auto& candidate = job.candidates[i];
    if (!candidate.scored || candidate.score >= job.report.baseline_score) continue;
    job.ranks[selected++] = {i, candidate.src, candidate.dst, candidate.lca,
                            candidate.score, candidate.ua_score};
  }
  job.report.rank_ns = clock_ns() - ranking;
  if (stop.stop_requested()) {
    job.report.cancelled = true; job.status = sampling_job_status::cancelled;
    return fail(job.problem, errc::unsupported, job.id, "radius collect cancelled before rank publication");
  }
  job.report.ranked_moves = selected; job.status = sampling_job_status::succeeded;
  return true;
}
} // namespace

bool run_radius_spr_collect(radius_spr_collect_job& job, ogi::stop_token stop) noexcept {
  const auto started = clock_ns(); error problem{}; uint64_t unused{};
  if (!preflight(&job, 1, nullptr, false, 0, unused, problem)) {
    job.problem = problem; job.status = sampling_job_status::failed; job.report = {};
    job.report.total_ns = clock_ns() - started; return false;
  }
  job.problem = {}; job.report = {}; job.status = sampling_job_status::running;
  const auto capacity = job.operation.mode == radius_spr_collect_mode::all_profitable
    ? job.operation.pair_cap : job.operation.max_moves;
  for (uint64_t i = 0; i < capacity; ++i) job.ranks[i] = {};
  struct elapsed {
    radius_spr_collect_report& report; uint64_t start;
    ~elapsed() { report.total_ns = clock_ns() - start; }
  } total{job.report, started};
  radius_spr_job scan{};
  scan.id = job.id; scan.working = job.working; scan.memory = job.memory;
  scan.options = job.options; scan.algorithm = job.algorithm;
  scan.operation = {job.operation.radius, job.operation.pair_cap, job.operation.scoring};
  scan.leaf_access = job.leaf_access;
  scan.candidates = job.candidates; scan.candidate_capacity = job.candidate_capacity;
  const bool complete = radius_spr_detail::run_scan(scan, stop);
  copy_scan(job.report, scan.report);
  if (!complete) { job.problem = scan.problem; job.status = scan.status; return false; }

  if (job.operation.mode == radius_spr_collect_mode::all_profitable)
    return publish_all(job,stop);

  // A bounded local selection prevents a stop/error from publishing a ranked
  // prefix. No caller rank is meaningful until ranked_moves is published below.
  radius_spr_rank chosen[radius_spr_rank_capacity]{}; uint64_t selected{};
  const auto ranking = clock_ns();
  const auto stopped = [&]() noexcept {
    if (!stop.stop_requested()) return false;
    job.report.cancelled = true; job.status = sampling_job_status::cancelled;
    return fail(job.problem, errc::unsupported, job.id, "radius collect cancelled before rank publication");
  };
  for (uint64_t i = 0; i < job.report.pairs; ++i) {
    if (stop.stop_requested()) {
      (void)stopped(); job.report.rank_ns = clock_ns() - ranking; return false;
    }
    const auto& candidate = job.candidates[i];
    if (!candidate.scored ||
        (job.operation.acceptance == radius_spr_collect_acceptance::strict_profitable
          ? candidate.score >= job.report.baseline_score
          : candidate.score > job.report.baseline_score)) continue;
    const radius_spr_rank move{i, candidate.src, candidate.dst, candidate.lca,
                               candidate.score, candidate.ua_score};
    const auto inserted=ogi::try_insert_bounded_sorted(chosen,size_t(job.operation.max_moves),
      size_t(selected),move,less);
    if(!inserted) {
      job.report.rank_ns=clock_ns()-ranking;job.status=sampling_job_status::failed;
      return fail(job.problem,inserted.error()==ogi::resource_errc::arithmetic_overflow?errc::overflow:errc::invalid_graph,
        job.id,"radius rank selection storage is invalid");
    }
    selected=inserted->count;
  }
  job.report.rank_ns = clock_ns() - ranking;
  if (stop.stop_requested()) { (void)stopped(); return false; }
  for (uint64_t i = 0; i < selected; ++i) job.ranks[i] = chosen[i];
  job.report.ranked_moves = selected; job.status = sampling_job_status::succeeded;
  return true;
}

bool radius_spr_collect_detail::check_jobs(radius_spr_collect_job* jobs, size_t count,
                                          memory_budget* controller, uint64_t aggregate,
                                          uint64_t& admission, error& err) noexcept {
  return preflight(jobs, count, controller, true, aggregate, admission, err);
}

namespace {
bool same_text(const graph& a,text_ref x,const graph& b,text_ref y) noexcept {
  if (x.size!=y.size || x.offset>a.strings.size() || x.size>a.strings.size()-x.offset ||
      y.offset>b.strings.size() || y.size>b.strings.size()-y.offset) return false;
  if (!x.size) return true;
  const auto left = ogi::range{a.strings.iter_at(x.offset), a.strings.iter_at(x.offset + x.size)};
  const auto right = ogi::range{b.strings.iter_at(y.offset), b.strings.iter_at(y.offset + y.size)};
  return ogi::equal(left, right);
}
bool mapped_domain(const graph& source,const working_tree& logical,error& err) noexcept {
  const auto* original=logical.source();
  if (!logical.usable() || logical.trial_pending() || !original ||
      source.nodes.size()!=logical.live_node_count() || source.edges.size()!=logical.live_edge_count() ||
      source.outgoing.size()!=source.edges.size() || source.incoming.size()!=source.edges.size() ||
      !same_text(source,source.reference_id,*original,original->reference_id) ||
      !same_text(source,source.reference_sequence,*original,original->reference_sequence))
    return fail(err,errc::invalid_graph,0,"mapped radius SPR SOURCE differs from restored logical WORK");
  uint64_t previous{};
  for (uint64_t i=0;i<source.nodes.size();++i) {
    const auto& n=source.nodes[i];
    if (n.source_id<0 || (i && uint64_t(n.source_id)<=previous) ||
        uint64_t(n.source_id)>=logical.node_slots())
      return fail(err,errc::invalid_graph,i,"mapped radius SPR source_id is not an increasing live coordinate");
    const auto id=uint64_t(n.source_id); previous=id; const auto& node=logical.node_at(id);
    if (!node.active || node.kind!=n.kind || (i==source.root)!=(id==logical.root()) ||
        n.outgoing_count!=node.child_count || n.outgoing_begin>source.outgoing.size() ||
        n.outgoing_count>source.outgoing.size()-n.outgoing_begin ||
        n.incoming_count!=(i==source.root ? 0u : 1u) || n.incoming_begin>source.incoming.size() ||
        n.incoming_count>source.incoming.size()-n.incoming_begin)
      return fail(err,errc::invalid_graph,id,"mapped radius SPR SOURCE live-node relation differs");
    if (n.incoming_count) {
      const auto incoming=source.incoming[n.incoming_begin];
      if (incoming>=source.edges.size() || node.parent_edge>=logical.edge_slots())
        return fail(err,errc::invalid_graph,id,"mapped radius SPR SOURCE incoming edge is outside its owner");
      const auto& a=source.edges[incoming]; const auto& b=logical.edge_at(node.parent_edge);
      if (a.child!=i || a.parent>=source.nodes.size() || !b.active || b.child!=id ||
          source.nodes[a.parent].source_id<0 || uint64_t(source.nodes[a.parent].source_id)!=b.parent)
        return fail(err,errc::invalid_graph,id,"mapped radius SPR SOURCE parent relation differs");
    }
    uint64_t edge=node.first_child;
    for (uint64_t k=0;k<n.outgoing_count;++k) {
      const auto index=source.outgoing[n.outgoing_begin+k];
      if (index>=source.edges.size() || edge>=logical.edge_slots())
        return fail(err,errc::invalid_graph,id,"mapped radius SPR SOURCE adjacency is outside its owner");
      const auto& a=source.edges[index]; const auto& b=logical.edge_at(edge);
      if (!b.active || b.parent!=id || a.parent!=i || a.child>=source.nodes.size() ||
          source.nodes[a.child].source_id<0 || uint64_t(source.nodes[a.child].source_id)!=b.child ||
          ogi::magic::memcmp(&a.weight,&b.weight,sizeof(a.weight)))
        return fail(err,errc::invalid_graph,id,"mapped radius SPR SOURCE ordered topology or weight differs");
      edge=b.next;
    }
    if (edge!=spr_no_id)
      return fail(err,errc::invalid_graph,id,"mapped radius SPR SOURCE omits a logical child");
    if (n.kind!=node_kind::leaf) continue; // Fresh Fitch may reassign interior states.
    if (node.source_node>=original->nodes.size())
      return fail(err,errc::invalid_graph,id,"mapped radius SPR logical leaf has no frozen payload");
    const auto& old=original->nodes[node.source_node];
    if (old.kind!=node_kind::leaf || !same_text(source,n.label,*original,old.label) ||
        n.compat_sample_present!=old.compat_sample_present ||
        (n.compat_sample_present && !same_text(source,n.compat_sample,*original,old.compat_sample)) || n.sample_count!=old.sample_count ||
        n.samples_begin>source.samples.size() || n.sample_count>source.samples.size()-n.samples_begin ||
        old.samples_begin>original->samples.size() || old.sample_count>original->samples.size()-old.samples_begin)
      return fail(err,errc::invalid_graph,id,"mapped radius SPR SOURCE leaf identity differs");
    for (uint64_t k=0;k<n.sample_count;++k)
      if (!same_text(source,source.samples[n.samples_begin+k],*original,original->samples[old.samples_begin+k]))
        return fail(err,errc::invalid_graph,id,"mapped radius SPR SOURCE sample identity differs");
    int order{};
    if (!original->genome_storage.compare(node.genome,source.genome_storage,n.genome,order,err)) return false;
    if (order) return fail(err,errc::invalid_graph,id,"mapped radius SPR SOURCE leaf genome differs");
  }
  const auto boundary=logical.boundary(); int order{};
  if (!boundary.storage || !boundary.storage->compare(boundary.genome,source.genome_storage,
      source.nodes[source.root].genome,order,err)) return false;
  return !order || fail(err,errc::invalid_graph,logical.root(),"mapped radius SPR SOURCE fixed UA differs");
}
}
namespace {
bool check_parallel(const radius_spr_parallel_job& job,const void* record,uint64_t record_bytes,bool packets,
    const sampling_spr_batch_metrics& batch, const error& output, bool& output_safe,
    memory_budget* controller, uint64_t aggregate, uint64_t& admission, error& err,bool retained=false) noexcept {
  const auto aligned = [](const void* p, size_t alignment) noexcept {
    return p && reinterpret_cast<uintptr_t>(p)%alignment == 0;
  };
  output_safe = false;
  if (overlap(&output,sizeof(output),record,record_bytes)) return fail(err,errc::invalid_graph,job.id,"parallel radius SPR error overlaps job");
  uint64_t lane_bytes{}, candidates{}, ranks{}, combined{};
  if (!checked_mul(job.lane_count,sizeof(radius_spr_parallel_lane),lane_bytes) ||
      !checked_mul(job.candidate_capacity,sizeof(radius_spr_candidate),candidates) ||
      !checked_mul(job.rank_capacity,sizeof(radius_spr_rank),ranks) ||
      !checked_add(lane_bytes,candidates,combined) || !checked_add(combined,ranks,combined) || combined > __SIZE_MAX__)
    return fail(err,errc::overflow,job.id,"parallel radius SPR caller spans overflow");
  const void* known[]{record,job.lanes,job.candidates,job.ranks,job.source,controller,&batch,&output,job.logical_work};
  const uint64_t sizes[]{record_bytes,lane_bytes,candidates,ranks,sizeof(graph),sizeof(memory_budget),sizeof(batch),sizeof(output),
    job.logical_work ? sizeof(working_tree) : 0};
  constexpr size_t roles=sizeof(known)/sizeof(*known);
  for (size_t a = 0; a < 7; ++a)
    if (overlap(&output,sizeof(output),known[a],sizes[a])) {
      return fail(err,errc::invalid_graph,job.id,"parallel radius SPR error overlaps caller records");
    }
  for (size_t a = 0; a < roles; ++a) {
    if (!fits(known[a],sizes[a])) return fail(err,errc::overflow,job.id,"parallel radius SPR address span overflow");
    for (size_t b = 0; b < a; ++b)
      if (overlap(known[a],sizes[a],known[b],sizes[b])) {
        return fail(err,errc::invalid_graph,job.id,"parallel radius SPR caller records overlap");
      }
  }
  if (!aligned(job.source,alignof(graph)) || !aligned(controller,alignof(memory_budget)) ||
      !aligned(job.lanes,alignof(radius_spr_parallel_lane)) || !job.lane_count || job.lane_count > 64 ||
      !aligned(job.candidates,alignof(radius_spr_candidate)) || !aligned(job.ranks,alignof(radius_spr_rank)) ||
      (job.logical_work && !aligned(job.logical_work,alignof(working_tree))))
    return fail(err,errc::invalid_graph,job.id,"parallel radius SPR needs valid pointer roles and lanes1..64");
  // The public diagnostic is not scratch: reject a raw role alias before
  // interpreting that address as WORK or a budget, and leave it untouched.
  for (size_t i = 0; i < job.lane_count; ++i) {
    const auto& lane = job.lanes[i];
    if (overlap(&output,sizeof(output),lane.working,sizeof(working_tree)) ||
        overlap(&output,sizeof(output),lane.working_memory,sizeof(memory_budget)) ||
        overlap(&output,sizeof(output),lane.memory,sizeof(memory_budget))) {
      return fail(err,errc::invalid_graph,i,"parallel radius SPR error overlaps lane owners");
    }
  }
  // Validate every pointer role against every known span BEFORE interpreting
  // a working object or budget. Raw aligned aliases must not become objects.
  for (size_t i = 0; i < job.lane_count; ++i) {
    const auto& lane = job.lanes[i];
    if (!aligned(lane.working,alignof(working_tree)) || !aligned(lane.working_memory,alignof(memory_budget)) ||
        !aligned(lane.memory,alignof(memory_budget)) || lane.status != sampling_job_status::pending)
      return fail(err,errc::invalid_graph,i,"parallel radius SPR lane objects are invalid");
    const void* objects[]{lane.working,lane.working_memory,lane.memory};
    const uint64_t widths[]{sizeof(working_tree),sizeof(memory_budget),sizeof(memory_budget)};
    for (size_t a = 0; a < 3; ++a) {
      if (!fits(objects[a],widths[a])) return fail(err,errc::overflow,i,"parallel radius SPR lane address overflow");
      for (size_t b = 0; b < roles; ++b)
        if (overlap(objects[a],widths[a],known[b],sizes[b]))
          return fail(err,errc::invalid_graph,i,"parallel radius SPR lane overlaps caller/source/controller");
      for (size_t k = 0; k < job.lane_count; ++k) {
        const auto& other = job.lanes[k];
        const void* others[]{other.working,other.working_memory,other.memory};
        for (size_t b = 0; b < 3; ++b)
          if ((i != k || a != b) && overlap(objects[a],widths[a],others[b],widths[b]))
            return fail(err,errc::invalid_graph,i,"parallel radius SPR lanes share writable owners");
      }
    }
  }
  const auto& source = *job.source;
  if (overlap(&output,sizeof(output),source.memory,sizeof(memory_budget))) {
    return fail(err,errc::invalid_graph,job.id,"parallel radius SPR error overlaps source budget");
  }
  if (!source.finalized || source.root >= source.nodes.size() ||
      !aligned(source.memory,alignof(memory_budget)) || !fits(source.memory,sizeof(memory_budget)))
    return fail(err,errc::invalid_graph,job.id,"parallel radius SPR source is not frozen and budgeted");
  for (size_t a = 0; a < roles; ++a)
    if (!(a == 5 && source.memory == controller) && overlap(source.memory,sizeof(memory_budget),known[a],sizes[a])) {
      return fail(err,errc::invalid_graph,job.id,"parallel radius SPR source budget overlaps records");
    }
  for (size_t i = 0; i < job.lane_count; ++i) {
    const auto& lane = job.lanes[i];
    const void* objects[]{lane.working,lane.working_memory,lane.memory};
    const uint64_t widths[]{sizeof(working_tree),sizeof(memory_budget),sizeof(memory_budget)};
    for (size_t a = 0; a < 3; ++a) {
      if (overlap(source.memory,sizeof(memory_budget),objects[a],widths[a]) ||
          (job.options.root_boundary.storage && overlap(job.options.root_boundary.storage,sizeof(genome_store),objects[a],widths[a])))
        return fail(err,errc::invalid_graph,i,"parallel radius SPR lane overlaps borrowed owners");
    }
  }
  const graph* logical_source{}; memory_budget* logical_memory{};
  if (job.logical_work) {
    const auto& logical=*job.logical_work;
    if (!logical.usable() || logical.trial_pending())
      return fail(err,errc::invalid_graph,job.id,"mapped radius SPR needs restored usable logical WORK");
    logical_source=logical.source(); logical_memory=logical.memory();
    if (!aligned(logical_source,alignof(graph)) || !fits(logical_source,sizeof(graph)) ||
        !aligned(logical_memory,alignof(memory_budget)) || !fits(logical_memory,sizeof(memory_budget)))
      return fail(err,errc::invalid_graph,job.id,"mapped radius SPR logical owners are invalid");
    const void* borrowed[]{logical_source,logical_memory};
    const uint64_t widths[]{sizeof(graph),sizeof(memory_budget)};
    for (size_t a=0;a<2;++a) {
      for (size_t k=0;k<roles;++k)
        if (!((a==0 && k==4 && logical_source==job.source) ||
              (a==1 && k==5 && logical_memory==controller)) &&
            overlap(borrowed[a],widths[a],known[k],sizes[k]))
          return fail(err,errc::invalid_graph,job.id,"mapped radius SPR logical owners overlap caller roles");
      if (overlap(borrowed[a],widths[a],source.memory,sizeof(memory_budget)) &&
          !(a==1 && logical_memory==source.memory))
        return fail(err,errc::invalid_graph,job.id,"mapped radius SPR logical owner overlaps SOURCE budget");
      for (size_t i=0;i<job.lane_count;++i) {
        const auto& lane=job.lanes[i];
        if (overlap(borrowed[a],widths[a],lane.working,sizeof(working_tree)) ||
            overlap(borrowed[a],widths[a],lane.working_memory,sizeof(memory_budget)) ||
            overlap(borrowed[a],widths[a],lane.memory,sizeof(memory_budget)))
          return fail(err,errc::invalid_graph,i,"mapped radius SPR lane overlaps logical owner");
      }
    }
    if (overlap(logical_source,sizeof(graph),logical_memory,sizeof(memory_budget)) ||
        !logical_source->finalized || logical_source->root>=logical_source->nodes.size() ||
        !aligned(logical_source->memory,alignof(memory_budget)) || !fits(logical_source->memory,sizeof(memory_budget)))
      return fail(err,errc::invalid_graph,job.id,"mapped radius SPR frozen logical source is invalid");
    const auto* budget=logical_source->memory;
    if ((budget!=logical_memory && overlap(budget,sizeof(memory_budget),logical_memory,sizeof(memory_budget))) ||
        (budget!=source.memory && overlap(budget,sizeof(memory_budget),source.memory,sizeof(memory_budget))))
      return fail(err,errc::invalid_graph,job.id,"mapped radius SPR borrowed budget objects partially overlap");
    for (size_t k=0;k<roles;++k)
      if (!(k==5 && budget==controller) && overlap(budget,sizeof(memory_budget),known[k],sizes[k]))
        return fail(err,errc::invalid_graph,job.id,"mapped radius SPR logical source budget overlaps records");
    for (size_t i=0;i<job.lane_count;++i) {
      const auto& lane=job.lanes[i];
      if (overlap(budget,sizeof(memory_budget),lane.working,sizeof(working_tree)) ||
          overlap(budget,sizeof(memory_budget),lane.working_memory,sizeof(memory_budget)) ||
          overlap(budget,sizeof(memory_budget),lane.memory,sizeof(memory_budget)))
        return fail(err,errc::invalid_graph,i,"mapped radius SPR logical source budget overlaps lane");
    }
    if (overlap(budget,sizeof(memory_budget),logical_source,sizeof(graph)))
      return fail(err,errc::invalid_graph,job.id,"mapped radius SPR logical budget overlaps source graph");
  }
  // One owned TREE boundary only: do not interpret arbitrary external stores
  // or silently omit a third budget from this request's admission.
  if ((job.options.root_boundary.storage && job.options.root_boundary.storage != &source.genome_storage) ||
      (!job.options.root_boundary.storage &&
       (job.options.root_boundary.genome.id || job.options.root_boundary.genome.count)))
    return fail(err,errc::invalid_graph,job.id,"parallel radius SPR boundary must belong to its source");
  // Only now is a diagnostic write proven disjoint from all known roles.
  // Earlier malformed geometry/aliases return without touching public error.
  output_safe = true;
  if(retained){
    if(!job.logical_work||job.logical_work->source()!=job.source)
      return fail(err,errc::invalid_graph,job.id,"retained SPR needs MAIN's original frozen source");
    const auto boundary=job.logical_work->boundary();
    if(!boundary.storage||boundary.storage!=&source.genome_storage)
      return fail(err,errc::invalid_graph,job.id,"retained SPR boundary has no frozen source store");
    if(job.options.root_boundary.storage){int order{};
      if(!source.genome_storage.compare(job.options.root_boundary.genome,boundary.genome,order,err))return false;
      if(order)return fail(err,errc::invalid_graph,job.id,"retained SPR boundary differs from MAIN");}
    if(job.logical_work->live_node_count()>job.options.max_nodes||job.logical_work->live_edge_count()>job.options.max_edges)
      return fail(err,errc::resource_limit,job.id,"retained SPR WORK exceeds live topology limits");
  }else if (job.logical_work && !mapped_domain(source,*job.logical_work,err)) return false;
  if (job.operation.scoring != working_fitch_scoring::full_tree &&
      job.operation.scoring != working_fitch_scoring::affected_ancestors)
    return fail(err,errc::invalid_graph,job.id,"invalid parallel radius SPR scoring policy");
  if(!radius_spr_detail::numeric_policy(job.algorithm,job.operation.scoring,err,job.id))return false;
  if(job.trial_history!=spr_trial_history::retain_history && job.trial_history!=spr_trial_history::reuse_scratch)
    return fail(err,errc::invalid_graph,job.id,"invalid parallel radius SPR trial history policy");
  if(job.source_policy!=radius_spr_source_policy::all_nodes &&
     job.source_policy!=radius_spr_source_policy::identical_sibling_leaves)
    return fail(err,errc::invalid_graph,job.id,"invalid parallel radius SPR source policy");
  if(packets && (job.mode!=radius_spr_collect_mode::ranked ||
      job.trial_history!=spr_trial_history::reuse_scratch || !job.candidate_capacity))
    return fail(err,errc::invalid_graph,job.id,"ranked packets need a positive packet span and explicit scratch reuse");
  const bool all = job.mode == radius_spr_collect_mode::all_profitable;
  if ((job.mode != radius_spr_collect_mode::ranked && !all) ||
      !job.operation.radius || !job.operation.pair_cap ||
      (all ? job.max_moves != 0 : !job.max_moves || job.max_moves > radius_spr_rank_capacity) ||
      (!packets && job.candidate_capacity < job.operation.pair_cap) ||
      job.rank_capacity < (all ? job.operation.pair_cap : job.max_moves) ||
      job.options.memory || !job.options.workers || job.options.workers > 256 || !job.algorithm.tile_sites ||
      (job.options.storage != storage_backend::chain && job.options.storage != storage_backend::cdra) ||
      (job.options.genomes != genome_mode::shared && job.options.genomes != genome_mode::copied) ||
      (job.leaf_access != working_fitch_leaf_access::point && job.leaf_access != working_fitch_leaf_access::stream) ||
      job.status != sampling_job_status::pending)
    return fail(err,errc::invalid_graph,job.id,"parallel radius SPR needs a TREE, fresh lanes and complete spans");
  const auto chunk = job.trial_history==spr_trial_history::reuse_scratch ? uint64_t{1} :
    job.operation.pair_cap/job.lane_count + uint64_t(job.operation.pair_cap%job.lane_count != 0);
  uint64_t node_bound{}, edge_bound{}, edges{};
  const auto base_nodes=retained?job.logical_work->node_slots():source.nodes.size();
  const auto base_edges=retained?job.logical_work->edge_slots():source.edges.size();
  if (!checked_mul(chunk,4,edges) || !checked_add(base_nodes,chunk,node_bound) ||
      !checked_add(base_edges,edges,edge_bound) || node_bound > uint64_t(__INT64_MAX__) ||
      edge_bound > uint64_t(__INT64_MAX__) || node_bound > __SIZE_MAX__/sizeof(spr_node) ||
      node_bound > __SIZE_MAX__/(2*sizeof(uint64_t)) || edge_bound > __SIZE_MAX__/sizeof(spr_edge))
    return fail(err,errc::overflow,job.id,"parallel radius SPR lane history plan overflows");
  admission = 0;
  memory_budget* borrowed[]{controller,source.memory,logical_memory,logical_source ? logical_source->memory : nullptr};
  for (size_t i=0;i<4;++i) if (borrowed[i]) {
    bool repeated{}; for (size_t j=0;j<i;++j) repeated=repeated||borrowed[j]==borrowed[i];
    if (!repeated && !checked_add(admission,borrowed[i]->current(),admission))
      return fail(err,errc::overflow,job.id,"parallel radius SPR borrowed owner admission overflows");
  }
  for (size_t i = 0; i < job.lane_count; ++i) {
    const auto& lane = job.lanes[i];
    if (lane.working->memory() || lane.working->source() || !lane.working_memory->limit() || !lane.memory->limit())
      return fail(err,errc::invalid_graph,i,"parallel radius SPR WORK must be fresh with positive private limits");
    if (!checked_add(admission,lane.working_memory->limit(),admission) ||
        !checked_add(admission,lane.memory->limit(),admission))
      return fail(err,errc::overflow,i,"parallel radius SPR advertised admission overflows");
  }
  return admission <= aggregate || fail(err,errc::resource_limit,job.id,"parallel radius SPR aggregate reservation exceeded");
}
} // namespace
bool radius_spr_collect_detail::check_parallel(const radius_spr_parallel_job& job,
    const sampling_spr_batch_metrics& batch,const error& output,bool& output_safe,
    memory_budget* controller,uint64_t aggregate,uint64_t& admission,error& err) noexcept {
  return ::ogi_phylo::check_parallel(job,&job,sizeof(job),false,batch,output,output_safe,controller,aggregate,admission,err);
}
bool radius_spr_collect_detail::check_ranked_packets(const radius_spr_ranked_packet_job& job,
    const sampling_spr_batch_metrics& batch,const error& output,bool& output_safe,
    memory_budget* controller,uint64_t aggregate,uint64_t& admission,error& err,bool retained) noexcept {
  return ::ogi_phylo::check_parallel(job.scan,&job,sizeof(job),true,batch,output,output_safe,controller,aggregate,admission,err,retained);
}

namespace {
radius_spr_job parallel_scan(radius_spr_parallel_job& job, size_t index) noexcept {
  auto& lane = job.lanes[index]; radius_spr_job scan{};
  scan.id = job.id; scan.working = lane.working; scan.memory = lane.memory;
  scan.options = job.options; scan.options.memory = lane.memory;
  scan.algorithm = job.algorithm; scan.operation = job.operation; scan.leaf_access = job.leaf_access;
  scan.candidates = job.candidates; scan.candidate_capacity = job.candidate_capacity;
  scan.report.baseline_score = job.report.scan.baseline_score;
  scan.report.baseline_ua_score = job.report.scan.baseline_ua_score;
  return scan;
}
}
bool radius_spr_collect_detail::initialize_parallel_lane(radius_spr_parallel_job& job,
    size_t i, error& err) noexcept {
  auto& lane = job.lanes[i]; auto options = job.options; options.memory = lane.working_memory;
  const auto chunk = job.trial_history==spr_trial_history::reuse_scratch ? uint64_t{1} :
    job.operation.pair_cap/job.lane_count + uint64_t(job.operation.pair_cap%job.lane_count != 0);
  const auto began = clock_ns();
  lane.initialized = lane.working->initialize(*job.source,options,err,{chunk});
  lane.initialize_ns = clock_ns()-began; job.report.initialize_ns += lane.initialize_ns;
  if (!lane.initialized) { lane.status = sampling_job_status::failed; lane.problem = err; return false; }
  ++job.report.initialized_lanes; return true;
}
namespace {
bool prepare_parallel(radius_spr_parallel_job& job,ogi::stop_token stop,error& err,
    working_fitch_detail::scan_index* index,bool packets,bool& enumerated,
    radius_spr_detail::source_filter* filter,bool retained=false,
    const working_fitch_detail::support_row_plan* plan=nullptr,bool seed_initial_score=false) noexcept {
  auto scan = parallel_scan(job,0);
  // The coordinator captures cold ownership before an optional joined ranged
  // fill. Do not mutate logical scores here, including on later CAP failure.
  const bool seed=seed_initial_score&&retained&&index;
  const bool baseline = radius_spr_detail::query_baseline(scan,stop,index,plan);
  bool agreed=baseline;
  if (baseline && job.logical_work && !seed && (scan.report.baseline_score!=job.logical_score ||
      scan.report.baseline_ua_score!=job.logical_ua_score)) {
    agreed=false;
    fail(scan.problem,errc::invalid_graph,job.id,"mapped radius SPR SOURCE baseline disagrees with logical TOTAL/UA");
  }
  if(agreed&&filter&&!filter->prepare(job,job.report.sources,stop,scan.problem,retained)){
    agreed=false;scan.report.cancelled=stop.stop_requested();
  }
  if(agreed&&!filter&&job.source_policy!=radius_spr_source_policy::all_nodes){
    agreed=false;
    fail(scan.problem,errc::invalid_graph,job.id,"parallel SPR source policy needs its prepared filter");
  }
  if (agreed) {
    enumerated=packets ? radius_spr_detail::count_pairs(scan,stop,job.logical_work,filter)
                       : radius_spr_detail::enumerate_pairs(scan,stop,job.logical_work,filter);
    job.report.journal_complete=enumerated&&!packets;
  }
  copy_scan(job.report.scan,scan.report); job.report.enumeration_ns = scan.report.scan_ns;
  job.report.scan.scan_ns = 0; // Joined range wall only; enumeration is separate.
  job.report.scan.initial_nodes = job.report.scan.live_nodes = job.lanes[0].working->live_node_count();
  job.report.scan.initial_edges = job.report.scan.live_edges = job.lanes[0].working->live_edge_count();
  if (job.logical_work) {
    job.report.scan.initial_node_slots=job.logical_work->node_slots();
    job.report.scan.initial_edge_slots=job.logical_work->edge_slots();
  }
  // The global record intentionally has no aggregate stable-ID inventories.
  if (!agreed || !enumerated) { err = scan.problem; return false; }
  if(packets)return true;
  const auto pairs = scan.report.pairs;
  const auto active = pairs < job.lane_count ? size_t(pairs) : job.lane_count;
  job.report.active_lanes = active;
  uint64_t begin{};
  for (size_t i = 0; i < active; ++i) {
    auto& lane = job.lanes[i]; lane.begin = begin;
    begin += pairs/active + uint64_t(i < pairs%active); lane.end = begin;
  }
  return true;
}
} // namespace
bool radius_spr_collect_detail::prepare_parallel(radius_spr_parallel_job& job,
    ogi::stop_token stop,error& err,working_fitch_detail::scan_index* index,
    radius_spr_detail::source_filter* filter) noexcept {
  bool enumerated{};return ::ogi_phylo::prepare_parallel(job,stop,err,index,false,enumerated,filter);
}
bool radius_spr_collect_detail::prepare_ranked_packets(radius_spr_ranked_packet_job& job,
    ogi::stop_token stop,error& err,working_fitch_detail::scan_index* index,
    radius_spr_detail::source_filter* filter,bool retained,const working_fitch_detail::support_row_plan* plan,
    bool seed_initial_score) noexcept {
  const bool ready=::ogi_phylo::prepare_parallel(job.scan,stop,err,index,true,job.packets.enumeration_complete,filter,retained,plan,seed_initial_score);
  if(!job.scan.logical_work){job.scan.report.scan.initial_node_slots=job.scan.source->nodes.size();
    job.scan.report.scan.initial_edge_slots=job.scan.source->edges.size();}
  return ready;
}
bool radius_spr_collect_detail::score_parallel_lane(radius_spr_parallel_job& job,
    size_t i,ogi::stop_token stop,const working_fitch_detail::scan_index::query_lane* binding,
    uint64_t candidate_base,bool retained) noexcept {
  auto scan = parallel_scan(job,i); auto& lane = job.lanes[i];
  const bool scored = radius_spr_detail::score_range(scan,lane.begin,lane.end,stop,binding,
    job.logical_work&&!retained ? job.source : nullptr,job.trial_history==spr_trial_history::reuse_scratch,candidate_base);
  lane.status = scan.status; lane.problem = scan.problem; lane.report = scan.report;
  return scored;
}
bool radius_spr_collect_detail::accumulate_parallel(radius_spr_parallel_job& job,error& err) noexcept {
  auto& out = job.report.scan;
  for (size_t i = 0; i < job.lane_count; ++i) {
    const auto& scan = job.lanes[i].report;
    if(!checked_add(out.invalid_pairs,scan.invalid_pairs,out.invalid_pairs)||
       !checked_add(out.scored_pairs,scan.scored_pairs,out.scored_pairs)||
       !checked_add(out.profitable_pairs,scan.improving,out.profitable_pairs)||
       !checked_add(out.ties,scan.ties,out.ties)||!checked_add(out.worse,scan.worse,out.worse)||
       !checked_add(out.query_count,scan.query_count,out.query_count))
      return fail(err,errc::overflow,job.id,"parallel radius SPR accumulated counts overflow");
    out.query_ns += scan.query_ns;
    out.cancelled = out.cancelled || scan.cancelled;
    if (job.operation.scoring == working_fitch_scoring::affected_ancestors) {
      auto& global = out.index; const auto& local = scan.index;
      if (!checked_add(global.query_attempts,local.query_attempts,global.query_attempts) ||
          !checked_add(global.queries,local.queries,global.queries) ||
          !checked_add(global.affected_nodes,local.affected_nodes,global.affected_nodes) ||
          !checked_add(global.node_site_cells,local.node_site_cells,global.node_site_cells) ||
          !checked_add(global.edge_site_cells,local.edge_site_cells,global.edge_site_cells) ||
          !checked_add(global.scratch_allocations,local.scratch_allocations,global.scratch_allocations) ||
          !checked_add(global.scratch_initialized_entries,local.scratch_initialized_entries,global.scratch_initialized_entries) ||
          !checked_add(global.scratch_reset_entries,local.scratch_reset_entries,global.scratch_reset_entries) ||
          !checked_add(global.support_cache_query_cells,local.support_cache_query_cells,global.support_cache_query_cells) ||
          !checked_add(global.support_cache_delta_cells,local.support_cache_delta_cells,global.support_cache_delta_cells) ||
          !checked_add(global.query_ns,local.query_ns,global.query_ns))
        return fail(err,errc::overflow,job.id,"parallel indexed Fitch query work overflows");
      if(!working_fitch_detail::accumulate_sparse_metrics(global,local,err))return false;
    }
  }
  return true;
}
bool radius_spr_collect_detail::rank_candidate(const radius_spr_candidate& candidate,uint64_t ordinal,
    uint64_t baseline,uint64_t limit,radius_spr_rank* chosen,uint64_t& selected,error& err) noexcept {
  if(!candidate.scored||candidate.score>=baseline)return true;
  const radius_spr_rank move{ordinal,candidate.src,candidate.dst,candidate.lca,candidate.score,candidate.ua_score};
  if(limit>__SIZE_MAX__||selected>__SIZE_MAX__)
    return fail(err,errc::overflow,ordinal,"radius rank selection extent overflows");
  const auto inserted=ogi::try_insert_bounded_sorted(chosen,size_t(limit),size_t(selected),move,less);
  if(!inserted)return fail(err,inserted.error()==ogi::resource_errc::arithmetic_overflow?errc::overflow:errc::invalid_graph,
    ordinal,"radius rank selection storage is invalid");
  selected=inserted->count;return true;
}
bool radius_spr_collect_detail::uniform_eligible(const radius_spr_candidate& candidate,
    uint64_t baseline,uint64_t threshold) noexcept {
  return candidate.valid&&candidate.scored&&
    (candidate.score<=baseline||candidate.score-baseline<=threshold);
}
bool radius_spr_collect_detail::finish_parallel(radius_spr_parallel_job& job, bool succeeded,
    ogi::stop_token stop, error& err) noexcept {
  if(!accumulate_parallel(job,err))return false;
  auto& out=job.report.scan;
  if (job.mode == radius_spr_collect_mode::all_profitable) {
    // The existing executor clears max_moves entries up front. ALL has K0,
    // so reset its complete span here on EVERY accepted runtime return.
    for (uint64_t i = 0; i < job.operation.pair_cap; ++i) job.ranks[i] = {};
    if (!succeeded) return false;
    radius_spr_collect_job publication{};
    publication.id = job.id; publication.candidates = job.candidates;
    publication.ranks = job.ranks; publication.report = out;
    const bool published = publish_all(publication,stop);
    out = publication.report; out.complete = published;
    if (!published) err = publication.problem;
    return published;
  }
  if (!succeeded) return false;
  const auto began = clock_ns();
  radius_spr_rank chosen[radius_spr_rank_capacity]{}; uint64_t selected{};
  for (uint64_t i = 0; i < out.pairs; ++i) {
    if (stop.stop_requested()) {
      out.cancelled = true; out.rank_ns = clock_ns()-began;
      return fail(err,errc::unsupported,job.id,"parallel radius SPR cancelled before rank publication");
    }
    if(!rank_candidate(job.candidates[i],i,out.baseline_score,job.max_moves,chosen,selected,err)) {
      out.rank_ns=clock_ns()-began;return false;
    }
  }
  out.rank_ns = clock_ns()-began;
  if (stop.stop_requested()) {
    out.cancelled = true;
    return fail(err,errc::unsupported,job.id,"parallel radius SPR cancelled before rank publication");
  }
  for (uint64_t i = 0; i < selected; ++i) job.ranks[i] = chosen[i];
  out.ranked_moves = selected; out.complete = true; return true;
}
} // namespace ogi_phylo
