#include <ogi_phylo/radius_spr_collect.hpp>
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
      (!all && (!job.operation.max_moves || job.operation.max_moves > 4)) ||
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
}
bool less(const radius_spr_rank& a, const radius_spr_rank& b) noexcept {
  return a.score < b.score || (a.score == b.score &&
    (a.src < b.src || (a.src == b.src && a.dst < b.dst)));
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
  scan.operation = {job.operation.radius, job.operation.pair_cap}; scan.leaf_access = job.leaf_access;
  scan.candidates = job.candidates; scan.candidate_capacity = job.candidate_capacity;
  const bool complete = radius_spr_detail::run_scan(scan, stop);
  copy_scan(job.report, scan.report);
  if (!complete) { job.problem = scan.problem; job.status = scan.status; return false; }

  if (job.operation.mode == radius_spr_collect_mode::all_profitable) {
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

  // A bounded local selection prevents a stop/error from publishing a ranked
  // prefix. No caller rank is meaningful until ranked_moves is published below.
  radius_spr_rank chosen[4]{}; uint64_t selected{};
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
    uint64_t at{}; while (at < selected && !less(move, chosen[at])) ++at;
    if (at == job.operation.max_moves) continue;
    if (selected < job.operation.max_moves) ++selected;
    for (auto j = selected - 1; j > at; --j) chosen[j] = chosen[j - 1];
    chosen[at] = move;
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
} // namespace ogi_phylo
