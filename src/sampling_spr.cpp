#include <ogi_phylo/sampling_spr.hpp>
#include <ogi_phylo/sampling_view.hpp>
#include <ogi_phylo/scored_spr.hpp>

namespace ogi_phylo {
namespace {
bool overlap(const void* left, uint64_t bytes, const void* right, uint64_t other) noexcept {
  const auto a = reinterpret_cast<uintptr_t>(left), b = reinterpret_cast<uintptr_t>(right);
  return a <= b ? b - a < bytes : a - b < other;
}
bool preflight(const sampling_spr_options& options, sampling_spr_job& job) noexcept {
  const auto* sample = job.sample;
  if (options.moves > 64 || !options.attempts || !sample ||
      reinterpret_cast<uintptr_t>(sample) % alignof(sampling_job) ||
      overlap(&job, sizeof(job), sample, sizeof(sampling_job)) ||
      sample->status != sampling_job_status::succeeded || !sample->options.memory ||
      !job.snapshot || reinterpret_cast<uintptr_t>(job.snapshot) % alignof(graph) ||
      overlap(&job, sizeof(job), job.snapshot, sizeof(graph)) ||
      job.snapshot == sample->output || job.snapshot->memory || job.snapshot->finalized ||
      job.snapshot->nodes.size() || job.snapshot->edges.size() ||
      (options.moves && (!job.moves || job.move_capacity < options.moves ||
        reinterpret_cast<uintptr_t>(job.moves) % alignof(spr_result))))
    return fail(job.problem, errc::invalid_graph, 0, "sample SPR needs a verified sample, fresh snapshot and bounded move records");
  uint64_t span{};
  if (!checked_mul(options.moves, sizeof(spr_result), span) || span > __SIZE_MAX__ ||
      (span && span > __UINTPTR_MAX__ - reinterpret_cast<uintptr_t>(job.moves)))
    return fail(job.problem, errc::overflow, 0, "sample SPR move-record span overflow");
  if (span && (overlap(job.moves, span, &job, sizeof(job)) ||
      overlap(job.moves, span, sample, sizeof(*sample)) ||
      overlap(job.moves, span, job.snapshot, sizeof(graph)) ||
      overlap(job.moves, span, sample->options.memory, sizeof(memory_budget))))
    return fail(job.problem, errc::invalid_graph, 0, "sample SPR move records overlap owners");
  if (sample->mode == sampling_output_mode::source_view) {
    if (sample->output || !sample->view || !sample->view->usable() ||
        sample->view->memory() != sample->options.memory ||
        job.snapshot == sample->view->source() ||
        (span && (overlap(job.moves, span, sample->view, sizeof(sampled_tree_view)) ||
          overlap(job.moves, span, sample->view->source(), sizeof(graph)) ||
          overlap(job.moves, span, sample->view->source()->memory, sizeof(memory_budget)))))
      return fail(job.problem, errc::invalid_graph, 0, "sample SPR needs the live frozen source view");
  } else if ((sample->mode != sampling_output_mode::owned &&
              sample->mode != sampling_output_mode::view_materialized) ||
             !sample->output || !sample->output->finalized ||
             sample->output->memory != sample->options.memory ||
             (span && overlap(job.moves, span, sample->output, sizeof(graph)))) {
    return fail(job.problem, errc::invalid_graph, 0, "sample SPR needs a finalized owned sample");
  }
  return true;
}
}

bool run_sample_spr(const sampling_spr_options& options, sampling_spr_job& job) noexcept {
  const auto started = clock_ns();
  if (!preflight(options, job)) {
    job.status = sampling_job_status::failed; job.total_ns = clock_ns() - started; return false;
  }
  const auto* sample = job.sample;
  auto* snapshot = job.snapshot;
  auto* moves = job.moves;
  const auto move_capacity = job.move_capacity;
  job = {.sample=sample, .snapshot=snapshot, .moves=moves, .move_capacity=move_capacity};
  job.status = sampling_job_status::running;
  auto& memory = *sample->options.memory;
  const auto allocations = memory.allocation_count(), copies = memory.tracked_copy_bytes();
  job.initial_rng_state = job.final_rng_state = scored_spr_seed(options.seed, sample->id);
  const bool success = [&]() noexcept {
    working_tree tree{};
    auto finish = [&](bool result) noexcept { job.spr = tree.metrics; return result; };
    auto stage = clock_ns();
    const bool initialized = sample->mode == sampling_output_mode::source_view ?
      tree.initialize(*sample->view, sample->options, job.problem, {.additional_node_slots=options.moves}) :
      tree.initialize(*sample->output, sample->options, job.problem, {.additional_node_slots=options.moves});
    job.initialize_ns = clock_ns() - stage;
    if (!initialized) return finish(false);
    stage = clock_ns();
    for (uint64_t step = 0; step < options.moves; ++step) {
      if (!tree.random_step(job.final_rng_state, options.attempts, moves[step], job.problem)) {
        job.moves_ns = clock_ns() - stage; return finish(false);
      }
      ++job.completed_moves;
    }
    job.moves_ns = clock_ns() - stage;
    stage = clock_ns();
    const bool valid = tree.validate(job.problem);
    job.validation_ns = clock_ns() - stage;
    if (!valid) return finish(false);
    stage = clock_ns();
    const bool emitted = tree.snapshot(*snapshot, sample->options, job.problem);
    job.snapshot_ns = clock_ns() - stage;
    if (!emitted) return finish(false);
    stage = clock_ns();
    // A direct view inherits its frozen source's UA state even when the
    // sample's caller supplied no explicit boundary. Validate against that
    // immutable owner, not the newly emitted graph (which is under test).
    // The graph initializer retains its existing boundary rules unchanged.
    auto verification = sample->options;
    const auto& base = sample->mode == sampling_output_mode::source_view ?
      *sample->view->source() : *sample->output;
    verification.root_boundary = {&base.genome_storage, base.nodes[base.root].genome};
    const bool verified = tree.verify_snapshot(*snapshot, job.problem) &&
      validate_semantics(*snapshot, verification, job.problem);
    job.verification_ns = clock_ns() - stage;
    if (!verified) return finish(false);
    stage = clock_ns();
    const bool consumed = consume_sample(*snapshot, job.consumer, job.problem);
    job.consumer_ns = clock_ns() - stage;
    return finish(consumed);
  }();
  // The local working tree has already released its storage here. The output
  // graph alone remains with the caller, independently owning its payload.
  job.allocation_delta = memory.allocation_count() - allocations;
  job.copy_delta = memory.tracked_copy_bytes() - copies;
  job.total_ns = clock_ns() - started;
  job.status = success ? sampling_job_status::succeeded : sampling_job_status::failed;
  return success;
}

}  // namespace ogi_phylo
