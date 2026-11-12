#include "rs_local_contributor_domain_internal.hpp"
#include "rs_local_experiment_internal.hpp"

namespace ogi_phylo {
namespace {
namespace local=rs_local_contributor_detail;
uint64_t minimum(uint64_t a,uint64_t b) noexcept{return a<b?a:b;}
}
bool rs_local_domain::inspect_continuation(rs_local_continuation_metrics& report,error& err) const noexcept {
  report={};err={};
  if(!data_)return fail(err,errc::invalid_graph,0,"continuation inspection needs a current owner");
  rs_local_domain_access::refresh(*data_);report.domain=data_->progress;
  report.admission=data_->refinement.continuation;return true;
}
bool rs_local_domain::admit_prepared_continuation(rs_local_query_basis expected,uint64_t expected_query,
    uint64_t expected_joint,uint64_t expected_old_ceiling,uint64_t new_joint_ceiling,
    uint64_t operation_work,rs_local_continuation_metrics& report,error& err) noexcept {
  report={};err={};
  if(!data_||!generation_)return fail(err,errc::invalid_graph,0,"continuation needs a current owner");
  auto& s=*data_;auto& history=s.refinement;
  const auto expose=[&]() noexcept {rs_local_domain_access::refresh(s);report.domain=s.progress;report.admission=history.continuation;};
  expose();
  if(expected.owner!=this||expected.generation!=generation_||!expected.revision||expected.revision!=s.model.revision){
    report.stale=true;return fail(err,errc::invalid_graph,expected.revision,"continuation basis is foreign or stale");}
  if(s.cursor.policy.experiment!=rs_locus_experiment_kind::large||history.continuation.present||history.fork_present||
     s.prepared||!s.verification.completed||!history.trials_known||
     s.budgets.context->current()||s.budgets.local_owner->current())
    return fail(err,errc::invalid_graph,0,"continuation needs an unextended closed large owner and empty private roles");
  const auto& query=s.queries.summary.last;
  if(!expected_query||expected_query!=s.queries.summary.attempts||query.ordinal!=expected_query||
     !query.verified||query.cancelled||query.outcome==rs_scaffold_outcome::unavailable||
     query.result_revision!=s.model.revision||query.after_work>s.cursor.acquisition.spent)
    return fail(err,errc::invalid_graph,expected_query,"continuation needs a fresh verified query of the current language");
  uint64_t joint{};
  if(!checked_add(history.acquisition_trials,history.summary.candidates_scored,joint)||
     !checked_add(joint,history.summary.seed_evaluations,joint))
    return fail(err,errc::overflow,0,"continuation actual joint trial history overflows");
  const auto old_ceiling=local::experiment_joint_ceiling(s.cursor.policy);
  if(expected_joint!=joint||expected_old_ceiling!=old_ceiling||joint!=old_ceiling||
     new_joint_ceiling<=old_ceiling||new_joint_ceiling>local::experiment_profile(rs_locus_experiment_kind::continued_large).trial_ceiling)
    return fail(err,errc::invalid_graph,joint,"continuation needs exact exhausted history and one explicit finite larger target");
  if(!operation_work||operation_work>local::experiment_work_ceiling)
    return fail(err,errc::invalid_graph,operation_work,"continuation needs explicit bounded operation WORK");
  if(!rs_local_domain_access::generation_available(*this,err))return false;
  const auto operation=minimum(operation_work,minimum(s.model.limits.kernel.work.max_work,
    s.cursor.policy.search.local.kernel.work.max_work));
  uint64_t after{},copied{};
  constexpr uint64_t copy_bytes=sizeof(rs_local_continuation_record)+sizeof(rs_locus_experiment_kind)+3*sizeof(uint64_t);
  if(s.cursor.remaining(local::work_role::acquisition,operation)<local::continuation_control_cells||
     !checked_add(s.cursor.acquisition.spent,local::continuation_control_cells,after)||
     !checked_add(s.progress.copy_bytes,copy_bytes,copied))
    return fail(err,errc::resource_limit,s.cursor.acquisition.spent,"continuation cannot admit its complete scalar publication");
  const rs_local_continuation_record record{s.model.revision,expected_query,joint,old_ceiling,new_joint_ceiling,
    s.cursor.acquisition.spent,after,local::continuation_control_cells,true};
  // All gates are unadmitted and leave the owner unchanged. The admitted
  // transaction below has no allocation, cancellation or fallible operation:
  // nine record cells, kind/target, spent and process generation =13 cells.
  // The current allowance was checked above and remains caller-confined.
  report.attempted=true;
  if(!s.cursor.absorb(local::work_role::acquisition,local::continuation_control_cells,err))return false;
  history.continuation=record;
  s.cursor.policy.experiment=rs_locus_experiment_kind::continued_large;
  s.cursor.policy.search.local.max_trials=new_joint_ceiling;
  rs_local_domain_access::installed(*this);
  s.budgets.controller->note_copy(copy_bytes);s.progress.copy_bytes=copied;
  report.work=local::continuation_control_cells;report.copy_bytes=copy_bytes;report.published=true;expose();return true;
}
} // namespace ogi_phylo
