#include <ogi_phylo/radius_spr_descent.hpp>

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
bool spans(const radius_spr_descent_job& job, uint64_t& candidates,
           uint64_t& epochs, error& err) noexcept {
  return (checked_mul(job.candidate_capacity, sizeof(radius_spr_candidate), candidates) &&
          checked_mul(job.epoch_capacity, sizeof(radius_spr_report), epochs) &&
          candidates <= __SIZE_MAX__ && epochs <= __SIZE_MAX__ &&
          fits(job.candidates, candidates) && fits(job.epochs, epochs)) ||
    fail(err, errc::overflow, job.id, "radius descent journal/report span overflow");
}
bool records(const radius_spr_descent_job& job, bool batch, error& err) noexcept {
  if (!job.working || reinterpret_cast<uintptr_t>(job.working) % alignof(working_tree) ||
      !fits(job.working, sizeof(working_tree)) ||
      !job.memory || reinterpret_cast<uintptr_t>(job.memory) % alignof(memory_budget) ||
      !fits(job.memory, sizeof(memory_budget)) || job.options.memory != job.memory ||
      !job.options.workers || job.options.workers > 256 || !job.algorithm.tile_sites ||
      !job.operation.radius || !job.operation.pair_cap || !job.operation.max_epochs ||
      !job.candidates || reinterpret_cast<uintptr_t>(job.candidates) % alignof(radius_spr_candidate) ||
      !job.epochs || reinterpret_cast<uintptr_t>(job.epochs) % alignof(radius_spr_report) ||
      job.candidate_capacity < job.operation.pair_cap || job.epoch_capacity < job.operation.max_epochs ||
      (job.leaf_access != working_fitch_leaf_access::point &&
       job.leaf_access != working_fitch_leaf_access::stream) ||
      (job.status != sampling_job_status::pending &&
       (batch || job.status != sampling_job_status::running)))
    return fail(err, errc::invalid_graph, job.id, "radius descent needs private owners and bounded journals");
  uint64_t candidates{}, epochs{};
  return spans(job, candidates, epochs, err);
}
bool preflight(radius_spr_descent_job* jobs, size_t count, memory_budget* controller,
               bool batch, uint64_t aggregate, uint64_t& admission, error& err) noexcept {
  uint64_t job_bytes{};
  if (!jobs || !count || reinterpret_cast<uintptr_t>(jobs) % alignof(radius_spr_descent_job) ||
      !checked_mul(count, sizeof(radius_spr_descent_job), job_bytes) || job_bytes > __SIZE_MAX__ ||
      !fits(jobs, job_bytes) || (batch && (!controller ||
        reinterpret_cast<uintptr_t>(controller) % alignof(memory_budget) ||
        !fits(controller, sizeof(memory_budget)))))
    return fail(err, errc::invalid_graph, 0, "invalid radius descent records/controller");
  if (controller && overlap(jobs, job_bytes, controller, sizeof(memory_budget)))
    return fail(err, errc::invalid_graph, 0, "radius descent records overlap controller");
  for (size_t i = 0; i < count; ++i) {
    if (!records(jobs[i], batch, err)) return false;
    for (size_t k = 0; k < i; ++k) if (jobs[i].id == jobs[k].id)
      return fail(err, errc::invalid_graph, i, "radius descent logical identities repeat");
  }
  // ALL raw writable spans are checked before interpreting a working pointer.
  // In particular an aligned address within a sibling epoch span is not an
  // owner, and a reset must not destroy that evidence before rejection.
  for (size_t i = 0; i < count; ++i) {
    const auto& job = jobs[i]; uint64_t candidates{}, epochs{};
    if (!spans(job, candidates, epochs, err)) return false;
    const void* values[]{job.working, job.memory, job.candidates, job.epochs};
    const uint64_t sizes[]{sizeof(working_tree), sizeof(memory_budget), candidates, epochs};
    for (size_t a = 0; a < 4; ++a) {
      if (overlap(values[a], sizes[a], jobs, job_bytes) ||
          (controller && overlap(values[a], sizes[a], controller, sizeof(memory_budget))))
        return fail(err, errc::invalid_graph, i, "radius descent storage overlaps records/controller");
      for (size_t k = 0; k < count; ++k) {
        const auto& other = jobs[k]; uint64_t other_candidates{}, other_epochs{};
        if (!spans(other, other_candidates, other_epochs, err)) return false;
        const void* others[]{other.working, other.memory, other.candidates, other.epochs};
        const uint64_t widths[]{sizeof(working_tree), sizeof(memory_budget), other_candidates, other_epochs};
        for (size_t b = 0; b < 4; ++b)
          if ((i != k || a != b) && overlap(values[a], sizes[a], others[b], widths[b]))
            return fail(err, errc::invalid_graph, i, "radius descent writable owners/spans overlap");
      }
    }
  }
  // Derived source/work descriptors remain raw until their aliases with ALL
  // caller storage are rejected as well. Source objects may be shared frozen.
  for (size_t i = 0; i < count; ++i) {
    const auto& working = *jobs[i].working;
    if (!working.usable() || working.trial_pending() || !working.source() || !working.memory() ||
        reinterpret_cast<uintptr_t>(working.source()) % alignof(graph) ||
        reinterpret_cast<uintptr_t>(working.memory()) % alignof(memory_budget) ||
        !fits(working.source(), sizeof(graph)) || !fits(working.memory(), sizeof(memory_budget)))
      return fail(err, errc::invalid_graph, i, "radius descent needs a usable nonpending private topology");
  }
  for (size_t i = 0; i < count; ++i) {
    const auto* source = jobs[i].working->source(); auto* work = jobs[i].working->memory();
    const void* derived[]{source, work}; const uint64_t widths[]{sizeof(graph), sizeof(memory_budget)};
    for (size_t a = 0; a < 2; ++a) {
      if (overlap(derived[a], widths[a], jobs, job_bytes) ||
          (controller && overlap(derived[a], widths[a], controller, sizeof(memory_budget))))
        return fail(err, errc::invalid_graph, i, "radius descent derived owners overlap records/controller");
      for (size_t k = 0; k < count; ++k) {
        const auto& other = jobs[k]; uint64_t candidates{}, epochs{};
        if (!spans(other, candidates, epochs, err)) return false;
        const void* known[]{other.working, other.memory, other.candidates, other.epochs};
        const uint64_t sizes[]{sizeof(working_tree), sizeof(memory_budget), candidates, epochs};
        for (size_t b = 0; b < 4; ++b)
          if (overlap(derived[a], widths[a], known[b], sizes[b]))
            return fail(err, errc::invalid_graph, i, "radius descent derived owners overlap writable storage");
        if ((a == 0 || i != k) && overlap(derived[a], widths[a], other.working->memory(), sizeof(memory_budget)))
          return fail(err, errc::invalid_graph, i, "radius descent private work budgets overlap");
        if (a == 1 && overlap(work, sizeof(memory_budget), other.working->source(), sizeof(graph)))
          return fail(err, errc::invalid_graph, i, "radius descent work budget overlaps borrowed source");
      }
    }
  }
  for (size_t i = 0; i < count; ++i) {
    const auto* source = jobs[i].working->source();
    if (!source->finalized || !source->memory ||
        reinterpret_cast<uintptr_t>(source->memory) % alignof(memory_budget) ||
        !fits(source->memory, sizeof(memory_budget)))
      return fail(err, errc::invalid_graph, i, "radius descent source is not frozen/budgeted");
  }
  for (size_t i = 0; i < count; ++i) {
    const auto* memory = jobs[i].working->source()->memory;
    if (overlap(memory, sizeof(memory_budget), jobs, job_bytes) ||
        (controller && overlap(memory, sizeof(memory_budget), controller, sizeof(memory_budget))))
      return fail(err, errc::invalid_graph, i, "radius descent source budget overlaps records/controller");
    for (size_t k = 0; k < count; ++k) {
      const auto& other = jobs[k]; uint64_t candidates{}, epochs{};
      if (!spans(other, candidates, epochs, err)) return false;
      const void* known[]{other.working, other.memory, other.candidates, other.epochs,
                          other.working->memory(), other.working->source()};
      const uint64_t sizes[]{sizeof(working_tree), sizeof(memory_budget), candidates, epochs,
                             sizeof(memory_budget), sizeof(graph)};
      for (size_t a = 0; a < 6; ++a)
        if (overlap(memory, sizeof(memory_budget), known[a], sizes[a]))
          return fail(err, errc::invalid_graph, i, "radius descent source budget overlaps private storage");
    }
  }
  admission = controller ? controller->current() : 0;
  for (size_t i = 0; i < count; ++i) {
    const auto& job = jobs[i]; const auto& working = *job.working;
    if (working.live_node_count() > job.options.max_nodes || working.live_edge_count() > job.options.max_edges)
      return fail(err, errc::resource_limit, i, "radius descent input exceeds graph bounds");
    uint64_t per_epoch{}, nodes{}, edges{}, node_bound{}, edge_bound{};
    if (!checked_add(job.operation.pair_cap, 1, per_epoch) ||
        !checked_mul(job.operation.max_epochs, per_epoch, nodes) || !checked_mul(nodes, 4, edges) ||
        !checked_add(working.node_slots(), nodes, node_bound) ||
        !checked_add(working.edge_slots(), edges, edge_bound) ||
        node_bound > uint64_t(__INT64_MAX__) || edge_bound > uint64_t(__INT64_MAX__) ||
        node_bound > __SIZE_MAX__ / sizeof(spr_node) || node_bound > __SIZE_MAX__ / (2 * sizeof(uint64_t)) ||
        edge_bound > __SIZE_MAX__ / sizeof(spr_edge))
      return fail(err, errc::overflow, i, "radius descent cumulative stable history bound overflow");
    if (controller) {
      bool first_source = true;
      for (size_t k = 0; k < i; ++k)
        if (jobs[k].working->source()->memory == working.source()->memory) first_source = false;
      if ((first_source && !checked_add(admission, working.source()->memory->current(), admission)) ||
          !checked_add(admission, working.memory()->limit(), admission) ||
          !checked_add(admission, job.memory->limit(), admission))
        return fail(err, errc::overflow, i, "radius descent aggregate reservation overflow");
    }
  }
  return !controller || admission <= aggregate ||
    fail(err, errc::resource_limit, 0, "radius descent aggregate reservation exceeded");
}
struct observation {
  radius_spr_descent_job& job;
  uint64_t allocations, copies, started;
  ~observation() {
    auto& report = job.report; const auto& working = *job.working;
    report.live_nodes = working.live_node_count(); report.live_edges = working.live_edge_count();
    report.node_slots = working.node_slots(); report.edge_slots = working.edge_slots();
    report.allocation_delta = job.memory->allocation_count() + working.memory()->allocation_count() - allocations;
    report.copy_delta = job.memory->tracked_copy_bytes() + working.memory()->tracked_copy_bytes() - copies;
    report.total_ns = clock_ns() - started;
  }
};
void accumulate(radius_spr_descent_report& out, const radius_spr_report& epoch) noexcept {
  out.pairs += epoch.pairs; out.invalid_pairs += epoch.invalid_pairs; out.scored_pairs += epoch.scored_pairs;
  out.improving += epoch.improving; out.ties += epoch.ties; out.worse += epoch.worse;
  out.query_count += epoch.query_count; out.baseline_ns += epoch.baseline_ns; out.scan_ns += epoch.scan_ns;
  out.replay_ns += epoch.replay_ns; out.validation_ns += epoch.validation_ns; out.query_ns += epoch.query_ns;
  if (epoch.baseline_scored) {
    if (!out.score_known) { out.initial_score = epoch.baseline_score; out.initial_ua_score = epoch.baseline_ua_score; }
    out.score_known = true; out.score = epoch.score; out.ua_score = epoch.ua_score;
  }
  out.last = epoch;
}
} // namespace

bool run_radius_spr_descent(radius_spr_descent_job& job, ogi::stop_token stop) noexcept {
  const auto started = clock_ns(); error problem{}; uint64_t unused{};
  if (!preflight(&job, 1, nullptr, false, 0, unused, problem)) {
    job.problem = problem; job.status = sampling_job_status::failed; job.report = {};
    job.report.total_ns = clock_ns() - started; return false;
  }
  job.problem = {}; job.report = {}; job.status = sampling_job_status::running;
  for (uint64_t i = 0; i < job.operation.max_epochs; ++i) job.epochs[i] = {};
  auto& report = job.report; const auto& working = *job.working;
  report.attempted = true;
  report.initial_nodes = working.live_node_count(); report.initial_edges = working.live_edge_count();
  report.initial_node_slots = working.node_slots(); report.initial_edge_slots = working.edge_slots();
  observation observed{job, job.memory->allocation_count() + working.memory()->allocation_count(),
                        job.memory->tracked_copy_bytes() + working.memory()->tracked_copy_bytes(), started};
  for (uint64_t i = 0; i < job.operation.max_epochs; ++i) {
    radius_spr_job epoch{};
    epoch.id = job.id; epoch.working = job.working; epoch.memory = job.memory;
    epoch.options = job.options; epoch.algorithm = job.algorithm;
    epoch.operation = {job.operation.radius, job.operation.pair_cap}; epoch.leaf_access = job.leaf_access;
    epoch.candidates = job.candidates; epoch.candidate_capacity = job.candidate_capacity;
    ++report.attempted_epochs;
    const bool okay = run_radius_spr(epoch, stop);
    job.epochs[i] = epoch.report; accumulate(report, epoch.report);
    if (!okay) {
      job.problem = epoch.problem; job.status = epoch.status;
      report.cancelled = epoch.report.cancelled; return false;
    }
    ++report.completed_epochs;
    if (!epoch.report.committed) {
      report.converged = true; job.status = sampling_job_status::succeeded; return true;
    }
    ++report.committed_epochs;
    if (i + 1 == job.operation.max_epochs) {
      // Nothing fallible and no cancellation fence follows this terminal
      // accepted winner. A later epoch, if allowed, owns its own stop fence.
      report.epoch_limit_reached = true; job.status = sampling_job_status::succeeded; return true;
    }
  }
  return true; // Positive max_epochs is established before any caller mutation.
}

bool radius_spr_descent_detail::check_jobs(radius_spr_descent_job* jobs, size_t count,
                                          memory_budget* controller, uint64_t aggregate,
                                          uint64_t& admission, error& err) noexcept {
  return preflight(jobs, count, controller, true, aggregate, admission, err);
}
} // namespace ogi_phylo
