#include <ogi_phylo/retained_spr.hpp>
#include <ogi_phylo/scored_spr.hpp>

namespace ogi_phylo {
namespace {
bool overlap(const void* a,uint64_t n,const void* b,uint64_t m) noexcept {
  if(!n||!m)return false;const auto x=reinterpret_cast<uintptr_t>(a),y=reinterpret_cast<uintptr_t>(b);
  return x<=y?y-x<n:x-y<m;
}
bool preflight(const retained_spr_job& j,error& err) noexcept {
  uint64_t span{};
  if(!j.working||reinterpret_cast<uintptr_t>(j.working)%alignof(working_tree)||!j.memory||
      reinterpret_cast<uintptr_t>(j.memory)%alignof(memory_budget)||j.options.memory!=j.memory||
      !j.algorithm.tile_sites||!j.operation.trials||j.operation.trials>64||!j.operation.attempts||
      !j.trials||reinterpret_cast<uintptr_t>(j.trials)%alignof(retained_spr_trial)||
      j.trial_capacity<j.operation.trials||
      (j.operation.rng_start!=retained_spr_rng_start::keyed&&j.operation.rng_start!=retained_spr_rng_start::continued)||
      (j.mode!=retained_spr_mode::direct&&j.mode!=retained_spr_mode::snapshot&&j.mode!=retained_spr_mode::compact_snapshot)||
      (j.leaf_access!=working_fitch_leaf_access::point&&j.leaf_access!=working_fitch_leaf_access::stream)||
      (j.mode!=retained_spr_mode::direct&&j.leaf_access!=working_fitch_leaf_access::point))
    return fail(err,errc::invalid_graph,0,"retained SPR needs independent working/scoring owners and bounded trials");
  if(!checked_mul(j.trial_capacity,sizeof(retained_spr_trial),span)||span>__SIZE_MAX__||
      span>__UINTPTR_MAX__-reinterpret_cast<uintptr_t>(j.trials))
    return fail(err,errc::overflow,0,"retained SPR trial span overflow");
  const void* known[]{&j,j.working,j.memory,j.trials};
  const uint64_t sizes[]{sizeof(j),sizeof(working_tree),sizeof(memory_budget),span};
  for(size_t a=0;a<4;++a)for(size_t b=0;b<a;++b)
    if(overlap(known[a],sizes[a],known[b],sizes[b]))
      return fail(err,errc::invalid_graph,0,"retained SPR known owners overlap");
  if(!j.working->usable()||j.working->trial_pending()||!j.working->source()||!j.working->memory()||
      j.memory==j.working->memory()||j.memory==j.working->source()->memory)
    return fail(err,errc::invalid_graph,0,"retained SPR needs a usable nonpending private topology");
  if(j.working->memory()==j.working->source()->memory)
    return fail(err,errc::invalid_graph,0,"retained SPR source and working budgets must differ");
  if(j.working->live_node_count()>j.options.max_nodes||j.working->live_edge_count()>j.options.max_edges)
    return fail(err,errc::resource_limit,0,"retained SPR input exceeds graph limits");
  const void* borrowed[]{j.working->source(),j.working->source()->memory,j.working->memory()};
  const uint64_t borrowed_sizes[]{sizeof(graph),sizeof(memory_budget),sizeof(memory_budget)};
  for(size_t a=0;a<3;++a)for(size_t b=0;b<4;++b)
    if(overlap(borrowed[a],borrowed_sizes[a],known[b],sizes[b]))
      return fail(err,errc::invalid_graph,0,"retained SPR records overlap borrowed owners");
  return true;
}
bool query(retained_spr_job& j,retained_spr_query& out) noexcept {
  const auto started=clock_ns();
  const bool ok=[&]() noexcept {
    graph projection{},output{};
    working_fitch_job score{.id=j.id,.input=j.working,.memory=j.memory,.options=j.options,
      .algorithm=j.algorithm,.mode=j.mode==retained_spr_mode::direct?working_fitch_mode::direct:
        j.mode==retained_spr_mode::compact_snapshot?working_fitch_mode::compact_snapshot:working_fitch_mode::snapshot,
      .leaf_access=j.leaf_access,
      .projection=j.mode!=retained_spr_mode::direct?&projection:nullptr,
      .output=j.mode!=retained_spr_mode::direct?&output:nullptr};
    const bool scored=run_working_fitch(score);
    out.score=score.score;out.ua_score=score.ua_score;out.direct=score.direct;out.compact=score.compact;
    out.reassignment=score.reassignment;out.validation=score.validation;
    out.snapshot_ns=score.snapshot_ns;out.verification_ns=score.verification_ns;
    out.initialize_ns=score.initialize_ns;out.score_ns=score.score_ns;
    out.allocation_delta=score.allocation_delta;out.copy_delta=score.copy_delta;
    out.projection_planned_bytes=projection.metrics.planned_bytes;
    out.projection_reserved_bytes=projection.metrics.reserved_bytes;
    out.projection_index_bytes=projection.genome_storage.index_bytes();
    out.projection_virtual_bytes=projection.metrics.virtual_bytes;
    out.output_planned_bytes=output.metrics.planned_bytes;out.output_reserved_bytes=output.metrics.reserved_bytes;
    out.output_index_bytes=output.genome_storage.index_bytes();out.output_virtual_bytes=output.metrics.virtual_bytes;
    if(!scored)j.problem=score.problem;
    return scored;
  }();
  // Includes destruction of both explicit control graphs and their storage.
  out.total_ns=clock_ns()-started;++j.query_count;return ok;
}
}

bool run_retained_spr(retained_spr_job& j,ogi::stop_token token) noexcept {
  const auto started=clock_ns();error problem{};
  if(!preflight(j,problem)) {
    j.problem=problem;j.status=sampling_job_status::failed;j.total_ns=clock_ns()-started;return false;
  }
  const auto id=j.id;auto* working=j.working;auto* memory=j.memory;const auto options=j.options;
  const auto algorithm=j.algorithm;const auto operation=j.operation;const auto mode=j.mode;const auto leaf_access=j.leaf_access;
  auto* trials=j.trials;const auto capacity=j.trial_capacity;
  j={.id=id,.working=working,.memory=memory,.options=options,.algorithm=algorithm,.operation=operation,
    .mode=mode,.leaf_access=leaf_access,.trials=trials,.trial_capacity=capacity,.status=sampling_job_status::running};
  for(uint64_t k=0;k<operation.trials;++k)trials[k]={};
  j.initial_rng_state=j.final_rng_state=operation.rng_start==retained_spr_rng_start::keyed?
    scored_spr_seed(operation.seed,id):operation.rng_state;
  j.initial_node_slots=working->node_slots();j.initial_edge_slots=working->edge_slots();
  auto& work_memory=*working->memory();
  const auto allocations=work_memory.allocation_count()+memory->allocation_count();
  const auto copies=work_memory.tracked_copy_bytes()+memory->tracked_copy_bytes();
  const auto exhausted_before=working->metrics.exhausted;
  auto stopped=[&]() noexcept {
    if(!token.stop_requested())return false;
    fail(j.problem,errc::unsupported,j.id,"retained SPR cancelled between synchronous trials");
    j.status=sampling_job_status::cancelled;return true;
  };
  const bool ok=[&]() noexcept {
    if(stopped())return false;
    auto stage=clock_ns();const bool initial_ok=query(j,j.initial);j.initial_score_ns=clock_ns()-stage;
    if(!initial_ok)return false;
    j.final_score=j.initial.score;j.final_ua_score=j.initial.ua_score;
    stage=clock_ns();
    for(uint64_t k=0;k<operation.trials;++k) {
      if(stopped()){j.trials_ns=clock_ns()-stage;return false;}
      auto& trial=trials[k];trial.state_before=j.final_rng_state;
      trial.incumbent_score=j.final_score;trial.incumbent_ua_score=j.final_ua_score;
      const auto attempted=working->metrics.attempted,rejected=working->metrics.rejected;
      spr_trial_token edit{};auto phase=clock_ns();
      const bool proposed=working->random_trial(j.final_rng_state,operation.attempts,trial.move,edit,j.problem);
      trial.proposal_ns=clock_ns()-phase;trial.state_after=j.final_rng_state;
      trial.attempts=working->metrics.attempted-attempted;trial.invalid_proposals=working->metrics.rejected-rejected;
      if(!proposed) {
        j.exhausted=working->metrics.exhausted-exhausted_before;
        j.trials_ns=clock_ns()-stage;return false;
      }
      trial.node_slots=working->node_slots();trial.edge_slots=working->edge_slots();
      trial.candidate_nodes=working->live_node_count();trial.candidate_edges=working->live_edge_count();
      auto cancel_pending=[&]() noexcept {
        if(!stopped())return false;
        error rollback_problem{};const auto rollback_started=clock_ns();
        if(!working->rollback_trial(edit,rollback_problem)) {
          j.problem=rollback_problem;j.status=sampling_job_status::failed;
        }
        trial.decision_ns+=clock_ns()-rollback_started;
        trial.retained_nodes=working->live_node_count();trial.retained_edges=working->live_edge_count();
        j.trials_ns=clock_ns()-stage;return true;
      };
      if(cancel_pending())return false;
      if(!query(j,trial.query)) {
        // Keep the scoring failure, but never return with its candidate active.
        error rollback_problem{};
        if(!working->rollback_trial(edit,rollback_problem))j.problem=rollback_problem;
        j.trials_ns=clock_ns()-stage;return false;
      }
      trial.candidate_score=trial.query.score;trial.candidate_ua_score=trial.query.ua_score;
      if(cancel_pending())return false;
      trial.accepted=trial.candidate_score<j.final_score;phase=clock_ns();
      const bool decided=trial.accepted?working->commit_trial(edit,j.problem):working->rollback_trial(edit,j.problem);
      trial.decision_ns=clock_ns()-phase;
      if(!decided){
        if(working->trial_pending()) {error rollback_problem{};
          if(!working->rollback_trial(edit,rollback_problem))j.problem=rollback_problem;}
        j.trials_ns=clock_ns()-stage;return false;
      }
      if(trial.accepted){++j.accepted;j.final_score=trial.candidate_score;j.final_ua_score=trial.candidate_ua_score;}
      else if(trial.candidate_score==j.final_score)++j.ties;else ++j.worse;
      trial.retained_nodes=working->live_node_count();trial.retained_edges=working->live_edge_count();++j.completed_trials;
    }
    j.trials_ns=clock_ns()-stage;stage=clock_ns();
    const bool valid=working->validate(j.problem);j.validation_ns=clock_ns()-stage;
    return valid&&!stopped();
  }();
  j.allocation_delta=work_memory.allocation_count()+memory->allocation_count()-allocations;
  j.copy_delta=work_memory.tracked_copy_bytes()+memory->tracked_copy_bytes()-copies;
  j.total_ns=clock_ns()-started;
  if(j.status!=sampling_job_status::cancelled)j.status=ok?sampling_job_status::succeeded:sampling_job_status::failed;
  return ok;
}

}  // namespace ogi_phylo
