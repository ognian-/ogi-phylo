#include <ogi_phylo/radius_spr_walk.hpp>
#include <ogi_phylo/scored_spr.hpp>
#include "radius_spr_internal.hpp"
#include <math.h>

namespace ogi_phylo {
bool validate_radius_spr_walk_selection(const radius_spr_walk_options& options,
                                       error& err, uint64_t offset) noexcept {
  if (options.selection != radius_spr_walk_selection::random_uniform &&
      options.selection != radius_spr_walk_selection::random_weighted)
    return fail(err, errc::invalid_graph, offset, "invalid radius walk selection policy");
  if (options.selection == radius_spr_walk_selection::random_weighted &&
      (!__builtin_isfinite(options.initial_temperature) || options.initial_temperature < 0 ||
       !__builtin_isfinite(options.cooling_rate) || options.cooling_rate < 0 || options.cooling_rate > 1))
    return fail(err, errc::invalid_graph, offset, "weighted radius walk needs finite temperature>=0 and cooling rate0..1");
  return true;
}
namespace {
bool overlap(const void* a, uint64_t n, const void* b, uint64_t m) noexcept {
  if (!n || !m) return false;
  const auto x = reinterpret_cast<uintptr_t>(a), y = reinterpret_cast<uintptr_t>(b);
  return x <= y ? y - x < n : x - y < m;
}
bool fits(const void* p, uint64_t bytes) noexcept {
  return bytes <= __UINTPTR_MAX__ - reinterpret_cast<uintptr_t>(p);
}
bool spans(const radius_spr_walk_job& job, uint64_t& candidates,
           uint64_t& steps, error& err) noexcept {
  uint64_t combined{};
  return (checked_mul(job.candidate_capacity, sizeof(radius_spr_candidate), candidates) &&
          checked_mul(job.step_capacity, sizeof(radius_spr_walk_step), steps) &&
          checked_add(candidates, steps, combined) && combined <= __SIZE_MAX__ &&
          fits(job.candidates, candidates) && fits(job.steps, steps)) ||
    fail(err, errc::overflow, job.id, "radius walk journal/report span overflow");
}
bool records(const radius_spr_walk_job& job, bool batch, bool coordinator, bool packets,error& err) noexcept {
  if(!radius_spr_detail::numeric_policy(job.algorithm,job.scoring,err,job.id))return false;
  if ((job.main_history!=radius_spr_walk_main_history::all_trials &&
       job.main_history!=radius_spr_walk_main_history::commits_only) ||
      (!coordinator && job.main_history!=radius_spr_walk_main_history::all_trials))
    return fail(err,errc::invalid_graph,job.id,"radius walk MAIN history policy requires matching coordinator execution");
  if (job.scoring!=working_fitch_scoring::full_tree && job.scoring!=working_fitch_scoring::affected_ancestors)
    return fail(err,errc::invalid_graph,job.id,"invalid radius walk scoring policy");
  if (!validate_radius_spr_walk_selection(job.operation, err, job.id)) return false;
  if(packets&&(!coordinator||job.main_history!=radius_spr_walk_main_history::commits_only||
      job.operation.selection!=radius_spr_walk_selection::random_uniform||!job.candidate_capacity))
    return fail(err,errc::invalid_graph,job.id,"bounded uniform WALK requires commits-only coordinator and a positive packet");
  if (!job.working || reinterpret_cast<uintptr_t>(job.working) % alignof(working_tree) ||
      !fits(job.working, sizeof(working_tree)) ||
      !job.memory || reinterpret_cast<uintptr_t>(job.memory) % alignof(memory_budget) ||
      !fits(job.memory, sizeof(memory_budget)) || job.options.memory != job.memory ||
      !job.options.workers || job.options.workers > 256 || !job.algorithm.tile_sites ||
      !job.operation.radius || !job.operation.pair_cap || !job.operation.max_steps ||
      !job.candidates || reinterpret_cast<uintptr_t>(job.candidates) % alignof(radius_spr_candidate) ||
      !job.steps || reinterpret_cast<uintptr_t>(job.steps) % alignof(radius_spr_walk_step) ||
      (!packets&&job.candidate_capacity < job.operation.pair_cap) || job.step_capacity < job.operation.max_steps ||
      (job.leaf_access != working_fitch_leaf_access::point &&
       job.leaf_access != working_fitch_leaf_access::stream) ||
      (job.status != sampling_job_status::pending &&
       (batch || job.status != sampling_job_status::running)))
    return fail(err, errc::invalid_graph, job.id, "radius walk needs private owners and bounded journals");
  uint64_t candidates{}, steps{};
  return spans(job, candidates, steps, err);
}
bool preflight(radius_spr_walk_job* jobs, size_t count, memory_budget* controller,
               bool batch, uint64_t aggregate, uint64_t& admission, error& err,
               bool coordinator = false,bool packets = false) noexcept {
  uint64_t job_bytes{};
  if (!jobs || !count || reinterpret_cast<uintptr_t>(jobs) % alignof(radius_spr_walk_job) ||
      !checked_mul(count, sizeof(radius_spr_walk_job), job_bytes) || job_bytes > __SIZE_MAX__ ||
      !fits(jobs, job_bytes) || (batch && (!controller ||
        reinterpret_cast<uintptr_t>(controller) % alignof(memory_budget) ||
        !fits(controller, sizeof(memory_budget)))))
    return fail(err, errc::invalid_graph, 0, "invalid radius walk records/controller");
  if (controller && overlap(jobs, job_bytes, controller, sizeof(memory_budget)))
    return fail(err, errc::invalid_graph, 0, "radius walk records overlap controller");
  uint64_t all_candidates{}, all_steps{}, all_bytes{};
  for (size_t i = 0; i < count; ++i) {
    if (!records(jobs[i], batch, coordinator, packets,err)) return false;
    uint64_t candidates{}, steps{};
    if (!spans(jobs[i], candidates, steps, err) ||
        !checked_add(all_candidates, candidates, all_candidates) ||
        !checked_add(all_steps, steps, all_steps) ||
        !checked_add(all_candidates, all_steps, all_bytes) || all_bytes > __SIZE_MAX__)
      return fail(err, errc::overflow, i, "radius walk combined batch journal spans overflow");
    for (size_t k = 0; k < i; ++k) if (jobs[i].id == jobs[k].id)
      return fail(err, errc::invalid_graph, i, "radius walk logical identities repeat");
  }
  // ALL raw writable spans are checked before interpreting a working pointer.
  // In particular an aligned address within a sibling step span is not an
  // owner, and a reset must not destroy that evidence before rejection.
  for (size_t i = 0; i < count; ++i) {
    const auto& job = jobs[i]; uint64_t candidates{}, steps{};
    if (!spans(job, candidates, steps, err)) return false;
    const void* values[]{job.working, job.memory, job.candidates, job.steps};
    const uint64_t sizes[]{sizeof(working_tree), sizeof(memory_budget), candidates, steps};
    for (size_t a = 0; a < 4; ++a) {
      if (overlap(values[a], sizes[a], jobs, job_bytes) ||
          (controller && overlap(values[a], sizes[a], controller, sizeof(memory_budget))))
        return fail(err, errc::invalid_graph, i, "radius walk storage overlaps records/controller");
      for (size_t k = 0; k < count; ++k) {
        const auto& other = jobs[k]; uint64_t other_candidates{}, other_steps{};
        if (!spans(other, other_candidates, other_steps, err)) return false;
        const void* others[]{other.working, other.memory, other.candidates, other.steps};
        const uint64_t widths[]{sizeof(working_tree), sizeof(memory_budget), other_candidates, other_steps};
        for (size_t b = 0; b < 4; ++b)
          if ((i != k || a != b) && overlap(values[a], sizes[a], others[b], widths[b]))
            return fail(err, errc::invalid_graph, i, "radius walk writable owners/spans overlap");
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
      return fail(err, errc::invalid_graph, i, "radius walk needs a usable nonpending private topology");
  }
  for (size_t i = 0; i < count; ++i) {
    const auto* source = jobs[i].working->source(); auto* work = jobs[i].working->memory();
    const void* derived[]{source, work}; const uint64_t widths[]{sizeof(graph), sizeof(memory_budget)};
    for (size_t a = 0; a < 2; ++a) {
      if (overlap(derived[a], widths[a], jobs, job_bytes) ||
          (controller && overlap(derived[a], widths[a], controller, sizeof(memory_budget))))
        return fail(err, errc::invalid_graph, i, "radius walk derived owners overlap records/controller");
      for (size_t k = 0; k < count; ++k) {
        const auto& other = jobs[k]; uint64_t candidates{}, steps{};
        if (!spans(other, candidates, steps, err)) return false;
        const void* known[]{other.working, other.memory, other.candidates, other.steps};
        const uint64_t sizes[]{sizeof(working_tree), sizeof(memory_budget), candidates, steps};
        for (size_t b = 0; b < 4; ++b)
          if (overlap(derived[a], widths[a], known[b], sizes[b]))
            return fail(err, errc::invalid_graph, i, "radius walk derived owners overlap writable storage");
        if ((a == 0 || i != k) && overlap(derived[a], widths[a], other.working->memory(), sizeof(memory_budget)))
          return fail(err, errc::invalid_graph, i, "radius walk private work budgets overlap");
        if (a == 1 && overlap(work, sizeof(memory_budget), other.working->source(), sizeof(graph)))
          return fail(err, errc::invalid_graph, i, "radius walk work budget overlaps borrowed source");
      }
    }
  }
  for (size_t i = 0; i < count; ++i) {
    const auto* source = jobs[i].working->source();
    if (!source->finalized || !source->memory ||
        reinterpret_cast<uintptr_t>(source->memory) % alignof(memory_budget) ||
        !fits(source->memory, sizeof(memory_budget)))
      return fail(err, errc::invalid_graph, i, "radius walk source is not frozen/budgeted");
  }
  for (size_t i = 0; i < count; ++i) {
    const auto* memory = jobs[i].working->source()->memory;
    if (overlap(memory, sizeof(memory_budget), jobs, job_bytes) ||
        (controller && overlap(memory, sizeof(memory_budget), controller, sizeof(memory_budget))))
      return fail(err, errc::invalid_graph, i, "radius walk source budget overlaps records/controller");
    for (size_t k = 0; k < count; ++k) {
      const auto& other = jobs[k]; uint64_t candidates{}, steps{};
      if (!spans(other, candidates, steps, err)) return false;
      const void* known[]{other.working, other.memory, other.candidates, other.steps,
                          other.working->memory(), other.working->source()};
      const uint64_t sizes[]{sizeof(working_tree), sizeof(memory_budget), candidates, steps,
                             sizeof(memory_budget), sizeof(graph)};
      for (size_t a = 0; a < 6; ++a)
        if (overlap(memory, sizeof(memory_budget), known[a], sizes[a]))
          return fail(err, errc::invalid_graph, i, "radius walk source budget overlaps private storage");
    }
  }
  admission = controller ? controller->current() : 0;
  for (size_t i = 0; i < count; ++i) {
    const auto& job = jobs[i]; const auto& working = *job.working;
    const auto& progress = job.continuation;
    if(progress.enabled&&progress.initialized&&
       (progress.source_policy!=radius_spr_source_policy::all_nodes&&
        (!coordinator||progress.source_policy!=radius_spr_source_policy::identical_sibling_leaves)))
      return fail(err,errc::invalid_graph,i,"radius walk source policy requires matching coordinator execution");
    if (progress.enabled && progress.initialized &&
        (progress.owner != job.working || progress.source != working.source() ||
         progress.id != job.id || progress.move_seed != job.operation.move_seed ||
         progress.worsening_budget != job.operation.worsening_budget ||
         progress.main_history != job.main_history ||
         progress.selection != job.operation.selection ||
         (job.operation.selection == radius_spr_walk_selection::random_weighted &&
          (progress.initial_temperature != job.operation.initial_temperature ||
           progress.cooling_rate != job.operation.cooling_rate ||
           !__builtin_isfinite(progress.temperature) || progress.temperature < 0)) ||
         progress.worsening_spent > progress.worsening_budget))
      return fail(err, errc::invalid_graph, i, "radius walk continuation does not match its trajectory");
    if (job.operation.selection == radius_spr_walk_selection::random_weighted &&
        progress.enabled && progress.initialized &&
        progress.cooling_step > __UINT64_MAX__ - job.operation.max_steps)
      return fail(err, errc::overflow, i, "radius walk cooling index exceeds supported range");
    if (working.live_node_count() > job.options.max_nodes || working.live_edge_count() > job.options.max_edges)
      return fail(err, errc::resource_limit, i, "radius walk input exceeds graph bounds");
    uint64_t per_step{1}, nodes{}, edges{}, node_bound{}, edge_bound{};
    if ((job.main_history==radius_spr_walk_main_history::all_trials &&
         !checked_add(job.operation.pair_cap,1,per_step)) ||
        !checked_mul(job.operation.max_steps, per_step, nodes) || !checked_mul(nodes, 4, edges) ||
        !checked_add(working.node_slots(), nodes, node_bound) ||
        !checked_add(working.edge_slots(), edges, edge_bound) ||
        node_bound > uint64_t(__INT64_MAX__) || edge_bound > uint64_t(__INT64_MAX__) ||
        node_bound > __SIZE_MAX__ / sizeof(spr_node) || node_bound > __SIZE_MAX__ / (2 * sizeof(uint64_t)) ||
        edge_bound > __SIZE_MAX__ / sizeof(spr_edge))
      return fail(err, errc::overflow, i, "radius walk cumulative stable history bound overflow");
    if (controller) {
      bool first_source = true;
      for (size_t k = 0; k < i; ++k)
        if (jobs[k].working->source()->memory == working.source()->memory) first_source = false;
      if ((first_source && !checked_add(admission, working.source()->memory->current(), admission)) ||
          !checked_add(admission, working.memory()->limit(), admission) ||
          !checked_add(admission, job.memory->limit(), admission))
        return fail(err, errc::overflow, i, "radius walk aggregate reservation overflow");
    }
  }
  return !controller || admission <= aggregate ||
    fail(err, errc::resource_limit, 0, "radius walk aggregate reservation exceeded");
}
void accumulate(radius_spr_walk_report& out, const radius_spr_walk_step& step) noexcept {
  const auto& scan = step.scan;
  out.pairs += scan.pairs; out.invalid_pairs += scan.invalid_pairs; out.scored_pairs += scan.scored_pairs;
  out.improving += scan.improving; out.ties += scan.ties; out.worse += scan.worse;
  out.query_count += scan.query_count;
  out.baseline_ns += scan.baseline_ns; out.scan_ns += scan.scan_ns; out.query_ns += scan.query_ns;
  out.selection_ns += step.selection_ns; out.replay_ns += step.replay_ns;
  out.validation_ns += step.validation_ns; out.rng_draws += step.rng_draws;
  out.cancelled = out.cancelled || step.cancelled;
  out.last = step;
}
bool stopped(radius_spr_walk_job& job, radius_spr_walk_step& step, ogi::stop_token stop) noexcept {
  if (!stop.stop_requested()) return false;
  step.cancelled = true; job.status = sampling_job_status::cancelled;
  fail(job.problem, errc::unsupported, job.id, "radius walk cancelled at a synchronous boundary");
  return true;
}
uint64_t mix(uint64_t value) noexcept {
  value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
  value = (value ^ (value >> 27)) * 0x94d049bb133111ebULL;
  return value ^ (value >> 31);
}
bool eligible(const radius_spr_candidate& candidate, uint64_t baseline,
              uint64_t threshold) noexcept {
  return radius_spr_collect_detail::uniform_eligible(candidate,baseline,threshold);
}
bool choose(radius_spr_walk_job& job, radius_spr_walk_step& step,
            ogi::stop_token stop) noexcept {
  if (step.eligible == 1) { step.chosen_ordinal = 0; return true; }
  const auto threshold = (uint64_t{0} - step.eligible) % step.eligible;
  for (;;) {
    if (stopped(job, step, stop)) return false;
    job.report.final_rng_state += 0x9e3779b97f4a7c15ULL;
    const auto value = mix(job.report.final_rng_state);
    ++step.rng_draws;
    if (value >= threshold) { step.chosen_ordinal = value % step.eligible; return true; }
  }
}
uint64_t cost(const radius_spr_candidate& candidate, uint64_t baseline) noexcept {
  return candidate.score > baseline ? candidate.score - baseline : 0;
}
double weight(const radius_spr_candidate& candidate, uint64_t baseline,
              uint64_t minimum, double temperature) noexcept {
  // Subtract BEFORE conversion: even adjacent huge uint64 costs stay distinct.
  return ::exp(-double(cost(candidate, baseline) - minimum) / temperature);
}
bool choose_weighted(radius_spr_walk_job& job, radius_spr_walk_step& step,
                     ogi::stop_token stop) noexcept {
  const auto baseline = step.scan.baseline_score;
  if (step.temperature < 1e-10) {
    uint64_t ordinal{}, best_score{}, best_src{}, best_dst{};
    bool found{};
    for (uint64_t c = 0; c < step.scan.pairs; ++c) {
      if (stopped(job, step, stop)) return false;
      const auto& candidate = job.candidates[c];
      if (!eligible(candidate, baseline, job.operation.accept_threshold)) continue;
      if (!found || candidate.score < best_score ||
          (candidate.score == best_score && (candidate.src < best_src ||
            (candidate.src == best_src && candidate.dst < best_dst)))) {
        found = true; best_score = candidate.score; best_src = candidate.src; best_dst = candidate.dst;
        step.chosen_ordinal = ordinal;
      }
      ++ordinal;
    }
    return true;
  }
  uint64_t minimum = __UINT64_MAX__, maximum{};
  for (uint64_t c = 0; c < step.scan.pairs; ++c) {
    if (stopped(job, step, stop)) return false;
    const auto& candidate = job.candidates[c];
    if (!eligible(candidate, baseline, job.operation.accept_threshold)) continue;
    const auto value = cost(candidate, baseline);
    if (value < minimum) minimum = value;
    if (value > maximum) maximum = value;
  }
  if (minimum == maximum) return choose(job, step, stop);
  double total{};
  uint64_t ordinal{}, support{}, last_positive{};
  for (uint64_t c = 0; c < step.scan.pairs; ++c) {
    if (stopped(job, step, stop)) return false;
    const auto& candidate = job.candidates[c];
    if (!eligible(candidate, baseline, job.operation.accept_threshold)) continue;
    const auto value = weight(candidate, baseline, minimum, step.temperature);
    if (value > 0) { total += value; ++support; last_positive = ordinal; }
    ++ordinal;
  }
  // The minimum-cost record contributes exactly exp(-0)=1. Every weight is
  // <=1 and the bounded uint64 candidate count cannot overflow a double sum.
  if (support == 1) { step.chosen_ordinal = last_positive; return true; }
  if (stopped(job, step, stop)) return false;
  job.report.final_rng_state += 0x9e3779b97f4a7c15ULL;
  const auto raw = mix(job.report.final_rng_state);
  ++step.rng_draws;
  const double target = double(raw >> 11) * 0x1p-53 * total;
  double cumulative{}; ordinal = 0;
  for (uint64_t c = 0; c < step.scan.pairs; ++c) {
    if (stopped(job, step, stop)) return false;
    const auto& candidate = job.candidates[c];
    if (!eligible(candidate, baseline, job.operation.accept_threshold)) continue;
    const auto value = weight(candidate, baseline, minimum, step.temperature);
    cumulative += value;
    if (value > 0 && target < cumulative) { step.chosen_ordinal = ordinal; return true; }
    ++ordinal;
  }
  step.chosen_ordinal = last_positive; // Floating prefix/target rounding only.
  return true;
}
} // namespace

bool radius_spr_walk_detail::select(radius_spr_walk_job& job, radius_spr_walk_step& step,
                                    ogi::stop_token stop) noexcept {
  return job.operation.selection == radius_spr_walk_selection::random_uniform
    ? choose(job, step, stop) : choose_weighted(job, step, stop);
}

radius_spr_walk_detail::segment_observation::segment_observation(radius_spr_walk_job& value,uint64_t began) noexcept
  :job{value},allocations{value.memory->allocation_count()+value.working->memory()->allocation_count()},
   copies{value.memory->tracked_copy_bytes()+value.working->memory()->tracked_copy_bytes()},started{began}{}
radius_spr_walk_detail::segment_observation::~segment_observation(){
  auto& out=job.report;const auto& working=*job.working;
  out.live_nodes=working.live_node_count();out.live_edges=working.live_edge_count();
  out.node_slots=working.node_slots();out.edge_slots=working.edge_slots();
  out.allocation_delta=job.memory->allocation_count()+working.memory()->allocation_count()-allocations;
  out.copy_delta=job.memory->tracked_copy_bytes()+working.memory()->tracked_copy_bytes()-copies;
  out.total_ns=clock_ns()-started;
  if(job.continuation.enabled){auto& progress=job.continuation;
    progress.rng_state=out.final_rng_state;progress.worsening_spent=out.trajectory_spent_after;
    progress.score_known=out.score_known;progress.score=out.score;progress.ua_score=out.ua_score;
    if(job.operation.selection==radius_spr_walk_selection::random_weighted){progress.temperature=out.temperature_after;progress.cooling_step=out.cooling_step_after;}
  }
}
void radius_spr_walk_detail::begin_segment(radius_spr_walk_job& job) noexcept {
  job.problem = {}; job.report = {}; job.status = sampling_job_status::running;
  for (uint64_t i = 0; i < job.operation.max_steps; ++i) job.steps[i] = {};
  auto& report = job.report; auto& working = *job.working;
  report.attempted = true;
  report.initial_nodes = working.live_node_count(); report.initial_edges = working.live_edge_count();
  report.initial_node_slots = working.node_slots(); report.initial_edge_slots = working.edge_slots();
  if (job.continuation.enabled) {
    auto& progress = job.continuation;
    if (!progress.initialized) {
      progress = {.enabled=true, .initialized=true, .owner=job.working, .source=working.source(),
                  .id=job.id, .move_seed=job.operation.move_seed, .worsening_budget=job.operation.worsening_budget,
                  .rng_state=scored_spr_seed(job.operation.move_seed, job.id), .selection=job.operation.selection,
                  .main_history=job.main_history};
      if (job.operation.selection == radius_spr_walk_selection::random_weighted) {
        progress.initial_temperature = progress.temperature = job.operation.initial_temperature;
        progress.cooling_rate = job.operation.cooling_rate;
      }
    }
    report.initial_rng_state = report.final_rng_state = progress.rng_state;
    report.trajectory_spent_before = report.trajectory_spent_after = progress.worsening_spent;
    report.score_known = progress.score_known;
    if (progress.score_known) {
      report.initial_score = report.score = progress.score;
      report.initial_ua_score = report.ua_score = progress.ua_score;
    }
    if (job.operation.selection == radius_spr_walk_selection::random_weighted) {
      report.temperature_before = report.temperature_after = progress.temperature;
      report.cooling_step_before = report.cooling_step_after = progress.cooling_step;
    }
  } else report.initial_rng_state = report.final_rng_state = scored_spr_seed(job.operation.move_seed, job.id);
  if (!job.continuation.enabled && job.operation.selection == radius_spr_walk_selection::random_weighted)
    report.temperature_before = report.temperature_after = job.operation.initial_temperature;
}
void radius_spr_walk_detail::begin_step(radius_spr_walk_job& job,radius_spr_walk_step& step) noexcept {
  auto& report=job.report;
  step.attempted = true;
  step.main_history = job.main_history;
  step.initial_rng_state = step.final_rng_state = report.final_rng_state;
  step.worsening_spent_before = step.worsening_spent_after = report.trajectory_spent_after;
  step.temperature = report.temperature_after; step.cooling_step = report.cooling_step_after;
  ++report.attempted_steps;
}
namespace {
bool consume_step(radius_spr_walk_job& job,radius_spr_walk_step& step,
    bool complete,uint64_t step_started,ogi::stop_token stop,bool chosen) noexcept {
  auto& report=job.report;auto& working=*job.working;
  const bool okay=[&]() noexcept {
      if (step.scan.baseline_scored) {
        if (!report.score_known) {
          report.initial_score = step.scan.baseline_score;
          report.initial_ua_score = step.scan.baseline_ua_score;
        }
        report.score_known = true;
        report.score = step.scan.baseline_score; report.ua_score = step.scan.baseline_ua_score;
      }
      if (!complete) {
        step.cancelled = step.cancelled||step.scan.cancelled; return false;
      }
      if (stopped(job, step, stop)) return false;
      if(!chosen){
        const auto selection_started = clock_ns();
        const bool selected = [&]() noexcept {
          for (uint64_t c = 0; c < step.scan.pairs; ++c) {
            if (stopped(job, step, stop)) return false;
            const auto& candidate = job.candidates[c];
            if (eligible(candidate, step.scan.baseline_score, job.operation.accept_threshold))
              ++step.eligible;
          }
          if (!step.eligible) return true;
          if (stopped(job, step, stop) || !radius_spr_walk_detail::select(job, step, stop)) return false;
          uint64_t ordinal{};
          for (uint64_t c = 0; c < step.scan.pairs; ++c) {
            if (stopped(job, step, stop)) return false;
            const auto& candidate = job.candidates[c];
            if (!eligible(candidate, step.scan.baseline_score, job.operation.accept_threshold)) continue;
            if (ordinal++ != step.chosen_ordinal) continue;
            step.chosen_index = c; step.src = candidate.src; step.dst = candidate.dst;
            step.lca = candidate.lca; step.chosen_score = candidate.score;
            step.chosen_ua_score = candidate.ua_score; step.selected = true;
            if (candidate.score > step.scan.baseline_score)
              step.worsening_delta = candidate.score - step.scan.baseline_score;
            return true;
          }
          return fail(job.problem, errc::invalid_graph, job.id, "radius walk eligible choice disappeared");
        }();
        step.selection_ns = clock_ns() - selection_started;
        if (!selected) return false;
      }
      if (!step.eligible) {
        step.completed = true; report.no_eligible = true;
        return true;
      }
      if(!step.selected)return fail(job.problem,errc::invalid_graph,job.id,"radius walk selected witness is absent");
      // Preflight bounds carried spending, and only this checked bound permits
      // an advance. Neither remaining budget nor committed sums can overflow.
      if (step.worsening_delta > job.operation.worsening_budget - report.trajectory_spent_after) {
        step.budget_blocked = step.completed = true;
        report.worsening_budget_exhausted = true;
        report.blocked_worsening = step.worsening_delta;
        return true;
      }
      // The scan baseline is restored exactly. Replay the chosen witness, not
      // scan.best_*, and do not issue a redundant score query.
      const auto replay_started = clock_ns();
      radius_spr_detail::replay_result replay{};
      const bool committed = radius_spr_detail::replay(working, step.src, step.dst, job.id,
                                                       replay, job.problem, stop);
      step.replay_ns = clock_ns() - replay_started;
      step.validation_ns = replay.validation_ns; step.move = replay.move;
      step.cancelled = replay.cancelled; step.committed = replay.committed;
      if (!committed) { job.status = replay.status; return false; }
      // Nothing fallible and no stop fence follows this accepted commit.
      step.completed = true; report.score = step.chosen_score; report.ua_score = step.chosen_ua_score;
      ++report.accepted_steps;
      if (step.chosen_score < step.scan.baseline_score) ++report.profitable_commits;
      else if (step.worsening_delta) {
        ++report.worsening_commits;
        report.worsening_spent += step.worsening_delta;
        report.trajectory_spent_after += step.worsening_delta;
        step.worsening_spent_after = report.trajectory_spent_after;
      } else ++report.neutral_commits;
      if (job.operation.selection == radius_spr_walk_selection::random_weighted) {
        report.temperature_after *= job.operation.cooling_rate;
        ++report.cooling_step_after;
      }
      return true;
    }();
    step.final_rng_state = report.final_rng_state;
    step.total_ns = clock_ns() - step_started;
    if (!okay) {
      step.problem = job.problem.code; step.problem_offset = job.problem.offset;
      accumulate(report, step);
      if (job.status != sampling_job_status::cancelled) job.status = sampling_job_status::failed;
      return false;
    }
    ++report.completed_steps; accumulate(report, step);
  return true;
}
} // namespace
bool radius_spr_walk_detail::consume_scan(radius_spr_walk_job& job,radius_spr_walk_step& step,
    bool complete,uint64_t started,ogi::stop_token stop) noexcept {
  return consume_step(job,step,complete,started,stop,false);
}
bool radius_spr_walk_detail::consume_choice(radius_spr_walk_job& job,radius_spr_walk_step& step,
    bool complete,uint64_t started,ogi::stop_token stop) noexcept {
  return consume_step(job,step,complete,started,stop,true);
}

bool run_radius_spr_walk(radius_spr_walk_job& job,ogi::stop_token stop) noexcept {
  const auto started=clock_ns();error problem{};uint64_t unused{};
  if(!preflight(&job,1,nullptr,false,0,unused,problem)){
    job.problem=problem;job.status=sampling_job_status::failed;job.report={};job.report.total_ns=clock_ns()-started;return false;
  }
  radius_spr_walk_detail::begin_segment(job);
  radius_spr_walk_detail::segment_observation observed{job,started};
  auto& report=job.report;
  for(uint64_t i=0;i<job.operation.max_steps;++i){auto& step=job.steps[i];
    radius_spr_walk_detail::begin_step(job,step);const auto step_started=clock_ns();
    radius_spr_job scan{};scan.id=job.id;scan.working=job.working;scan.memory=job.memory;
    scan.options=job.options;scan.algorithm=job.algorithm;scan.operation={job.operation.radius,job.operation.pair_cap,job.scoring};
    scan.leaf_access=job.leaf_access;scan.candidates=job.candidates;scan.candidate_capacity=job.candidate_capacity;
    const bool complete=radius_spr_detail::run_scan(scan,stop);step.scan=scan.report;
    if(!complete){job.problem=scan.problem;job.status=scan.status;}
    if(!radius_spr_walk_detail::consume_scan(job,step,complete,step_started,stop))return false;
    if(report.no_eligible||report.worsening_budget_exhausted){job.status=sampling_job_status::succeeded;return true;}
    if(i+1==job.operation.max_steps){report.step_limit_reached=true;job.status=sampling_job_status::succeeded;return true;}
  }
  return true;
}

bool radius_spr_walk_detail::check_jobs(radius_spr_walk_job* jobs, size_t count,
                                       memory_budget* controller, uint64_t aggregate,
                                       uint64_t& admission, error& err,bool coordinator,bool packets) noexcept {
  return preflight(jobs, count, controller, true, aggregate, admission, err,coordinator,packets);
}
} // namespace ogi_phylo

