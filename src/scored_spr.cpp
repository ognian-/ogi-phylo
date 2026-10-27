#include <ogi_phylo/scored_spr.hpp>

namespace ogi_phylo {
namespace {

struct phase_timer {
  uint64_t& elapsed;
  uint64_t started{clock_ns()};
  ~phase_timer() { elapsed = clock_ns() - started; }
};

// Capture before the local working owner releases its pool. The acquired pool
// geometry is history, while the independently owned snapshot remains live.
struct working_observation {
  const working_tree& owner;
  spr_metrics& metrics;
  ~working_observation() { metrics = owner.metrics; }
};

uint64_t random_value(uint64_t& state) noexcept {
  if (!state) state = 0x9e3779b97f4a7c15ULL;
  state ^= state >> 12;
  state ^= state << 25;
  state ^= state >> 27;
  return state * 2685821657736338717ULL;
}

bool fresh(const graph& value) noexcept {
  return !value.memory && !value.finalized && !value.nodes.size() &&
    !value.edges.size() && !value.mutations.size() && !value.alleles.size() &&
    !value.strings.size() && !value.samples.size() && !value.annotations.size() &&
    !value.outgoing.size() && !value.incoming.size() && !value.topological.size();
}

bool span(const void* pointer, uint64_t count, uint64_t element_size,
          uint64_t alignment, uintptr_t& begin, uintptr_t& end) noexcept {
  uint64_t bytes{};
  begin = reinterpret_cast<uintptr_t>(pointer);
  if (!pointer || begin % alignment || !checked_mul(count, element_size, bytes) ||
      bytes > __SIZE_MAX__ || bytes > uintptr_t(-1) - begin) return false;
  end = begin + uintptr_t(bytes);
  return true;
}

}  // namespace

uint64_t scored_spr_seed(uint64_t campaign_seed, uint64_t logical_id) noexcept {
  // SplitMix64's counter stream indexed directly by logical ID. Every operation
  // wraps modulo 2^64, including logical_id + 1; no scheduling state is shared.
  uint64_t value = campaign_seed + 0x9e3779b97f4a7c15ULL * (logical_id + 1);
  value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
  value = (value ^ (value >> 27)) * 0x94d049bb133111ebULL;
  return value ^ (value >> 31);
}

bool score_spr_candidate(scored_spr_job& job, error& err,
                         ogi::stop_token cancellation) noexcept {
  job.metrics = {};
  phase_timer total{job.metrics.total_ns};
  job.metrics.initial_state = job.metrics.final_state = job.options.seed;
  job.problem = {};
  err = {};
  auto failed = [&]() noexcept {
    job.problem = err;
    job.status = scored_spr_status::failed;
    return false;
  };
  auto stopped = [&]() noexcept {
    if (!cancellation.stop_requested()) return false;
    fail(err, errc::unsupported, job.id, "scored SPR candidate cancelled between phases");
    job.problem = err;
    job.status = scored_spr_status::cancelled;
    return true;
  };

  if (job.status != scored_spr_status::pending && job.status != scored_spr_status::running) {
    fail(err, errc::invalid_graph, job.id, "scored SPR candidate must be pending or running");
    return failed();
  }
  job.status = scored_spr_status::running;
  const auto* source = job.incumbent;
  const auto& options = job.options;
  auto snapshot_options = options.snapshot;
  if (!source || !source->memory || !source->finalized || !source->nodes.size() ||
      !job.snapshot || !job.output || job.snapshot == job.output ||
      job.snapshot == source || job.output == source ||
      !fresh(*job.snapshot) || !fresh(*job.output) ||
      !options.snapshot.memory || !options.output.memory ||
      options.snapshot.memory == options.output.memory ||
      options.snapshot.memory == source->memory || options.output.memory == source->memory ||
      options.snapshot.memory->current() || options.output.memory->current()) {
    fail(err, errc::invalid_graph, job.id, "scored SPR needs a frozen incumbent and fresh independent graphs/budgets");
    return failed();
  }
  if (!options.max_attempts || !options.algorithm.tile_sites ||
      !options.snapshot.workers || options.snapshot.workers > 256 ||
      !options.output.workers || options.output.workers > 256 ||
      (options.prescribed && (!options.prescribed_count || options.prescribed_count > options.max_attempts)) ||
      (!options.prescribed && options.prescribed_count)) {
    fail(err, errc::resource_limit, job.id, "invalid scored SPR attempts, prescribed pairs or algorithm plan");
    return failed();
  }
  const auto attempts = options.prescribed ? uint64_t(options.prescribed_count) : options.max_attempts;
  uintptr_t proposal_begin{}, proposal_end{};
  if (attempts > __SIZE_MAX__ || job.proposal_capacity < attempts ||
      !span(job.proposals, attempts, sizeof(scored_spr_proposal), alignof(scored_spr_proposal),
            proposal_begin, proposal_end)) {
    fail(err, errc::resource_limit, job.id, "scored SPR proposal log is too short or unrepresentable");
    return failed();
  }
  auto aliases_log = [&](const void* object, uint64_t bytes) noexcept {
    uintptr_t begin{}, end{};
    return !span(object, 1, bytes, 1, begin, end) ||
      (begin < proposal_end && proposal_begin < end);
  };
  if (aliases_log(&job, sizeof(job)) || aliases_log(source, sizeof(graph)) ||
      aliases_log(job.snapshot, sizeof(graph)) || aliases_log(job.output, sizeof(graph))) {
    fail(err, errc::invalid_graph, job.id, "scored SPR proposal log aliases an owner or job object");
    return failed();
  }
  if (options.prescribed) {
    uintptr_t pair_begin{}, pair_end{};
    if (!span(options.prescribed, attempts, sizeof(scored_spr_pair), alignof(scored_spr_pair),
              pair_begin, pair_end) ||
        (pair_begin < proposal_end && proposal_begin < pair_end)) {
      fail(err, errc::invalid_graph, job.id, "scored SPR prescribed pairs alias proposal log or have an invalid span");
      return failed();
    }
  }
  if (stopped()) return false;

  {
    working_tree owner{};
    working_observation observed{owner, job.metrics.working};
    {
      phase_timer initialize{job.metrics.initialize_ns};
      if (!owner.initialize(*source, snapshot_options, err, {.additional_node_slots = 1})) return failed();
      snapshot_options.root_boundary = options.snapshot.root_boundary.storage
        ? root_genome_boundary{&source->genome_storage, source->nodes[source->root].genome}
        : root_genome_boundary{};
    }
    if (stopped()) return false;
    {
      phase_timer proposals{job.metrics.proposal_ns};
      for (uint64_t attempt = 0; attempt < attempts; ++attempt) {
        if (stopped()) return false;
        auto& record = job.proposals[size_t(attempt)];
        record = {};
        record.attempt = attempt + 1;
        record.state_before = job.metrics.final_state;
        if (options.prescribed) {
          record.src = options.prescribed[size_t(attempt)].src;
          record.dst = options.prescribed[size_t(attempt)].dst;
        } else {
          // Before the first accepted edit all IDs are active runtime indices.
          // Rejected edits do not change topology or the active-ID inventory.
          record.src = random_value(job.metrics.final_state) % source->nodes.size();
          record.dst = random_value(job.metrics.final_state) % source->nodes.size();
        }
        record.state_after = job.metrics.final_state;
        ++job.metrics.attempted;
        spr_result result{};
        error proposal_error{};
        const bool applied = options.allow_binary_sibling_regraft
          ? owner.apply_regraft(record.src,record.dst,result,proposal_error)
          : owner.apply(record.src,record.dst,result,proposal_error);
        if (applied) {
          record.accepted = true;
          ++job.metrics.accepted;
          job.metrics.move = result;
          break;
        }
        record.code = proposal_error.code;
        record.offset = proposal_error.offset;
        if (proposal_error.code != errc::invalid_graph) {
          err = proposal_error;
          return failed();
        }
        ++job.metrics.rejected;
      }
    }
    if (stopped()) return false;
    if (!job.metrics.accepted) {
      ++owner.metrics.exhausted;
      job.status = scored_spr_status::exhausted;
      return true;
    }
    if (!owner.validate(err)) return failed();
    if (stopped()) return false;
    {
      phase_timer snapshot{job.metrics.snapshot_ns};
      if (!owner.snapshot(*job.snapshot, snapshot_options, err)) return failed();
    }
    if (stopped()) return false;
    {
      phase_timer verification{job.metrics.snapshot_verify_ns};
      if (!owner.verify_snapshot(*job.snapshot, err)) return failed();
    }
    if (stopped()) return false;
    {
      phase_timer semantics{job.metrics.snapshot_semantics_ns};
      if (!validate_semantics(*job.snapshot, snapshot_options, err)) return failed();
    }
  }
  // There is no remaining mutable working owner, borrowed topology or genome
  // handle in the independently owned pre-Fitch snapshot.
  if (stopped()) return false;
  tree_fitch fitch{};
  {
    phase_timer prepare{job.metrics.fitch_prepare_ns};
    if (snapshot_options.root_boundary.storage)
      snapshot_options.root_boundary = {&job.snapshot->genome_storage, job.snapshot->nodes[job.snapshot->root].genome};
    if (!fitch.initialize(*job.snapshot, snapshot_options, err)) return failed();
  }
  if (stopped()) return false;
  if (!fitch.reassign(*job.output, options.output, options.algorithm,
                       job.metrics.reassignment, err)) return failed();
  if (stopped()) return false;
  if (!fitch.verify(*job.output, options.output, options.algorithm,
                     err, &job.metrics.validation)) return failed();
  if (stopped()) return false;
  job.status = scored_spr_status::scored;
  return true;
}

bool select_scored_spr(const scored_spr_job* jobs, size_t count,
                       uint64_t incumbent_score, scored_spr_selection& selection,
                       error& err) noexcept {
  selection = {};
  selection.score = incumbent_score;
  err = {};
  uintptr_t begin{}, end{};
  if (!count || !span(jobs, count, sizeof(scored_spr_job), alignof(scored_spr_job), begin, end))
    return fail(err, errc::invalid_graph, 0, "scored SPR selection needs a nonempty valid job span");
  for (size_t i = 0; i < count; ++i) {
    for (size_t j = 0; j < i; ++j)
      if (jobs[i].id == jobs[j].id)
        return fail(err, errc::invalid_graph, jobs[i].id, "scored SPR selection needs unique logical IDs");
    if ((jobs[i].status != scored_spr_status::scored && jobs[i].status != scored_spr_status::exhausted) ||
        jobs[i].problem.code != errc::none)
      return fail(err, errc::invalid_graph, jobs[i].id, "scored SPR selection cannot discard unfinished, failed or cancelled contenders");
  }
  for (size_t i = 0; i < count; ++i) {
    if (jobs[i].status == scored_spr_status::exhausted) continue;
    const auto score = jobs[i].metrics.reassignment.score;
    if (score < selection.score ||
        (selection.improved && score == selection.score && jobs[i].id < selection.id)) {
      selection = {true, jobs[i].id, uint64_t(i), score};
    }
  }
  return true;
}

}  // namespace ogi_phylo
