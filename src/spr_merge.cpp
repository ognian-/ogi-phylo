#include <ogi_phylo/spr_merge.hpp>
#include <ogi_phylo/sampling_view.hpp>
#include <ogi_phylo/scored_spr.hpp>

namespace ogi_phylo {
namespace {
bool overlap(const void* left, uint64_t bytes, const void* right, uint64_t other) noexcept {
  if (!bytes || !other) return false;
  const auto a = reinterpret_cast<uintptr_t>(left), b = reinterpret_cast<uintptr_t>(right);
  return a <= b ? b-a < bytes : a-b < other;
}
bool preflight(const spr_merge_options& options, const spr_merge_job& job, error& err) noexcept {
  const auto* sample=job.sample;
  if (options.spr.moves>64 || !options.spr.attempts ||
      (options.mode!=spr_merge_mode::direct && options.mode!=spr_merge_mode::snapshot) ||
      !sample || reinterpret_cast<uintptr_t>(sample)%alignof(sampling_job) ||
      sample->status!=sampling_job_status::succeeded ||
      sample->mode!=sampling_output_mode::source_view || sample->output ||
      !sample->options.memory || !sample->view || !sample->view->usable() ||
      sample->view->memory()!=sample->options.memory ||
      !job.working || reinterpret_cast<uintptr_t>(job.working)%alignof(working_tree) ||
      (options.mode==spr_merge_mode::direct ? job.projection!=nullptr :
        (!job.projection || reinterpret_cast<uintptr_t>(job.projection)%alignof(graph))))
    return fail(err,errc::invalid_graph,0,"SPR merge preparation needs a verified source view and fresh private owners");
  uint64_t bytes{};
  if (!checked_mul(job.move_capacity,sizeof(spr_result),bytes) || bytes>__SIZE_MAX__ ||
      (bytes && bytes>__UINTPTR_MAX__-reinterpret_cast<uintptr_t>(job.moves)))
    return fail(err,errc::overflow,0,"SPR merge transcript span overflow");
  if (job.move_capacity<options.spr.moves ||
      (bytes && (!job.moves || reinterpret_cast<uintptr_t>(job.moves)%alignof(spr_result))))
    return fail(err,errc::invalid_graph,0,"SPR merge needs bounded move transcript storage");
  const void* owners[]{&job,sample,job.working,job.projection,sample->view,
    sample->view->source(),sample->options.memory,sample->view->source()->memory,&options};
  const uint64_t sizes[]{sizeof(job),sizeof(*sample),sizeof(working_tree),
    job.projection?sizeof(graph):0,sizeof(sampled_tree_view),sizeof(graph),
    sizeof(memory_budget),sizeof(memory_budget),sizeof(options)};
  for (size_t i=0;i<sizeof(owners)/sizeof(*owners);++i) {
    if (overlap(job.moves,bytes,owners[i],sizes[i]))
      return fail(err,errc::invalid_graph,0,"SPR merge transcript overlaps borrowed or mutable owners");
    for (size_t j=0;j<i;++j) {
      // Source and its budget may alias neither sample-private storage nor
      // one another; repeated pointers in this list indicate invalid owners.
      if (overlap(owners[i],sizes[i],owners[j],sizes[j]))
        return fail(err,errc::invalid_graph,0,"SPR merge owners overlap");
    }
  }
  // Only dereference writable owner pointers after all known owner/record
  // aliases are rejected. An aligned pointer into a sample or this job is not
  // a working_tree/graph object, and even a read-only freshness query would
  // otherwise violate that object's type/lifetime contract.
  if (job.working->memory() || job.working->usable() ||
      (job.projection && (job.projection->memory || job.projection->finalized ||
        job.projection->nodes.size() || job.projection->edges.size())))
    return fail(err,errc::invalid_graph,0,"SPR merge preparation needs fresh private owners");
  return true;
}
}

bool run_prepare_spr_merge(const spr_merge_options& options, spr_merge_job& job) noexcept {
  const auto started=clock_ns(); error problem{};
  if (!preflight(options,job,problem)) {
    job.problem=problem; job.status=sampling_job_status::failed;
    job.total_ns=clock_ns()-started; return false;
  }
  const auto* sample=job.sample; auto* working=job.working; auto* projection=job.projection;
  auto* moves=job.moves; const auto capacity=job.move_capacity;
  job={.sample=sample,.working=working,.projection=projection,.moves=moves,.move_capacity=capacity};
  job.status=sampling_job_status::running;
  auto& memory=*sample->options.memory;
  const auto allocations=memory.allocation_count(),copies=memory.tracked_copy_bytes();
  job.initial_rng_state=job.final_rng_state=scored_spr_seed(options.spr.seed,sample->id);
  const bool success=[&]() noexcept {
    auto stage=clock_ns();
    const bool initialized=working->initialize(*sample->view,sample->options,job.problem,
      {.additional_node_slots=options.capacity.additional_node_slots>options.spr.moves?
        options.capacity.additional_node_slots:options.spr.moves});
    job.initialize_ns=clock_ns()-stage;
    if (!initialized) return false;
    stage=clock_ns();
    for (uint64_t i=0;i<options.spr.moves;++i) {
      if (!working->random_step(job.final_rng_state,options.spr.attempts,moves[i],job.problem)) {
        job.moves_ns=clock_ns()-stage; return false;
      }
      ++job.completed_moves;
    }
    job.moves_ns=clock_ns()-stage; stage=clock_ns();
    const bool valid=working->validate(job.problem); job.validation_ns=clock_ns()-stage;
    if (!valid || !projection) return valid;
    stage=clock_ns(); const bool emitted=working->snapshot(*projection,sample->options,job.problem);
    job.snapshot_ns=clock_ns()-stage; if (!emitted) return false;
    auto verification=sample->options; const auto& source=*sample->view->source();
    verification.root_boundary={&source.genome_storage,source.nodes[source.root].genome};
    stage=clock_ns();
    const bool verified=working->verify_snapshot(*projection,job.problem) &&
      validate_semantics(*projection,verification,job.problem);
    job.verification_ns=clock_ns()-stage; return verified;
  }();
  job.spr=working->metrics;
  job.allocation_delta=memory.allocation_count()-allocations;
  job.copy_delta=memory.tracked_copy_bytes()-copies;
  job.total_ns=clock_ns()-started;
  job.status=success?sampling_job_status::succeeded:sampling_job_status::failed;
  return success;
}
}  // namespace ogi_phylo
