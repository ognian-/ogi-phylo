#include "rs_local_contributor_domain_internal.hpp"

namespace ogi_phylo {
bool rs_local_domain::fork_checkpoint(const char* path,rs_local_fork_request request,
    rs_local_domain_budgets budgets,const load_options& output,rs_checkpoint_budgets native,memory_budget& io,
    rs_chart_persistence_limits limits,uint64_t& extra_persistence_work,rs_local_fork_metrics& report,error& err) noexcept {
  report={};
  if(data_||!rs_local_domain_access::generation_available(*this,err))return err.code!=errc::none?false:
    fail(err,errc::invalid_graph,0,"local fork requires an empty destination");
  if(!request.added_work||request.added_work>600000000000ULL||request.inherited_actual_trials>12672320)
    return fail(err,errc::invalid_graph,0,"local fork requires explicit finite additional W and actual trials");
  rs_local_domain imported;
  if(!imported.restore_selected(path,budgets,output,native,io,limits,extra_persistence_work,report.persistence,err,18))return false;
  // The inner import owns a private temporary. Only final child installation
  // below publishes the fork to the caller's destination.
  report.persistence.published=false;
  auto& s=*imported.data_;auto& lineage=s.refinement;
  if(lineage.fork_present)return fail(err,errc::unsupported,0,"refork of an already forked local owner is unsupported");
  const auto parent_W=s.cursor.acquisition,parent_P=s.cursor.persistence;
  uint64_t Wlimit{},Wspent{},Pspent{},actual_import{},joint{};
  if(!checked_add(parent_W.limit,request.added_work,Wlimit)||Wlimit>600000000000ULL||
     !checked_add(parent_W.spent,request.extra_work,Wspent)||Wspent>parent_W.limit||
     !checked_add(report.persistence.work,18,actual_import)||actual_import>s.persistence_work_limit||actual_import>limits.work.max_work||
     !checked_add(parent_P.spent,18,Pspent)||Pspent>parent_P.limit||!checked_add(extra_persistence_work,18,joint))
    return fail(err,errc::resource_limit,0,"local fork grant or inclusive import allowance is unavailable");
  uint64_t lower=s.cursor.moves;
  if(lineage.trials_known){if(!checked_add(lineage.acquisition_trials,lineage.summary.candidates_scored,lower)||
      !checked_add(lower,lineage.summary.seed_evaluations,lower))
      return fail(err,errc::overflow,0,"local fork known trial total overflows");}
  uint64_t refined{};
  if(!checked_add(lineage.summary.candidates_scored,lineage.summary.seed_evaluations,refined))
    return fail(err,errc::overflow,0,"local fork refinement trial total overflows");
  if(request.inherited_actual_trials<lower||request.inherited_actual_trials<refined)
    return fail(err,errc::invalid_graph,0,"local fork inherited actual trials omit saved work");
  const auto saved_P=parent_P.spent-extra_persistence_work;
  const rs_local_fork_record record{s.imported_archive_bytes,s.imported_archive_checksum,parent_W.limit,parent_W.spent,
    parent_P.limit,saved_P,s.model.revision,s.cursor.next_rng,s.cursor.rows.size(),s.model.contexts.size(),
    request.extra_work,request.added_work,joint,request.inherited_actual_trials};
  // Everything that can fail has completed. These18 literal scalar
  // publications are inside the SAME import call and cumulative P allowance.
  lineage.fork=record;lineage.fork_present=true;lineage.trials_known=true;
  lineage.acquisition_trials=request.inherited_actual_trials-refined;
  s.cursor.acquisition.limit=Wlimit;s.cursor.acquisition.spent=Wspent;s.cursor.persistence.spent=Pspent;
  extra_persistence_work=joint;
  budgets.controller->note_copy(sizeof(record)+2*sizeof(bool)+3*sizeof(uint64_t));
  report.persistence.work=actual_import;report.persistence.domain.allowances={Wlimit,Wspent,parent_P.limit,Pspent};
  report.lineage=record;report.inherited_actual_trials=request.inherited_actual_trials;
  data_=imported.data_;memory_=imported.memory_;imported.data_=nullptr;imported.memory_=nullptr;
  rs_local_domain_access::installed(*this);rs_local_domain_access::refresh(*data_);
  report.persistence.domain=data_->progress;report.persistence.published=report.published=true;return true;
}
} // namespace ogi_phylo
