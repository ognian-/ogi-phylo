#include "rs_local_experiment_internal.hpp"
#include "rs_local_contributor_domain_internal.hpp"

namespace ogi_phylo {
namespace rs_local_contributor_detail {
experiment_profile_limits experiment_profile(rs_locus_experiment_kind kind) noexcept {
  switch(kind){
    case rs_locus_experiment_kind::legacy:return {experiment_work_ceiling,experiment_trial_ceiling,true,false,false,false,1,1};
    case rs_locus_experiment_kind::moderate:return {experiment_work_ceiling,experiment_trial_ceiling,true,true,false,true,1,2};
    case rs_locus_experiment_kind::large:return {2000000000000ULL,experiment_trial_ceiling,true,true,true,true,2,3};
    case rs_locus_experiment_kind::continued_large:return {2000000000000ULL,continued_trial_ceiling,true,true,true,false,3,4};
    case rs_locus_experiment_kind::scaffold:return {2000000000000ULL,experiment_trial_ceiling,true,true,true,true,4,5};
  }
  return {};
}
bool is_fresh_experiment(rs_locus_experiment_kind kind) noexcept {return experiment_profile(kind).fresh;}
uint64_t experiment_cumulative_ceiling(rs_locus_experiment_kind kind) noexcept {return experiment_profile(kind).cumulative_work;}
uint64_t experiment_joint_ceiling(const rs_locus_trajectory_limits& policy,bool narrow_saved) noexcept {
  auto limit=experiment_profile(policy.experiment).trial_ceiling;
  if((narrow_saved||policy.experiment==rs_locus_experiment_kind::continued_large)&&policy.search.local.max_trials<limit)
    limit=policy.search.local.max_trials;
  return limit;
}
bool trial_bound(const rs_locus_trajectory_limits& p,uint64_t leaves,uint64_t& out,error& err) noexcept {
  uint64_t nodes{},raw{},starts{};
  if(!leaves||!checked_mul(leaves,2,nodes)||!nodes||!checked_mul(nodes-1,nodes-1,raw)||
     !checked_mul(raw,p.search.starts,starts)||!checked_mul(starts,p.search.max_sweeps,out))
    return fail(err,errc::overflow,leaves,"local experiment trial geometry overflows");
  if(out>p.search.local.max_trials)out=p.search.local.max_trials;
  return true;
}
bool policy_geometry(const rs_locus_trajectory_limits& p,rs_local_experiment_geometry& out,error& err) noexcept {
  out={};const auto& s=p.search;const auto& l=s.local;
  const auto profile=experiment_profile(p.experiment);
  const bool modern=profile.modern,large=profile.large;
  if(!profile.known)
    return fail(err,errc::invalid_graph,0,"unknown local experiment policy");
  const auto maximum_leaves=large?1300u:modern?300u:100u;
  const auto minimum_leaves=large?301u:modern?101u:3u;
  if(!p.max_loci||p.max_loci>16||p.domain!=rs_locus_search_domain::whole_locus||
     p.endpoint_storage!=rs_locus_endpoint_storage::owned_local||p.whole.min_leaves<minimum_leaves||
     p.whole.min_leaves>p.whole.max_leaves||p.whole.max_leaves>maximum_leaves||
     !p.whole.retain_per_locus||p.whole.retain_per_locus>2||!s.starts||s.starts>10||
     !s.max_sweeps||s.max_sweeps>3||s.perturbations>(modern?16u:1u)||s.max_keys>128||s.max_donors>16||
     !l.max_nodes||(modern&&(l.max_nodes>100000||l.kernel.work.max_work>experiment_work_ceiling))||!l.workers||l.workers>4||
     !l.kernel.work.max_work||!l.kernel.max_classes||!l.kernel.tile_classes||l.kernel.tile_classes>64||
     !l.cut_batch||l.cut_batch>8||(!modern&&l.cut_batch!=1)||l.max_trials>profile.trial_ceiling)
    return fail(err,errc::invalid_graph,0,"local experiment policy exceeds its bounded route");
  uint64_t doubled{};
  if(!checked_mul(p.whole.max_leaves,2,doubled)||!doubled||
     !checked_mul(doubled-1,doubled-1,out.raw_moves)||
     !checked_mul(p.max_loci,p.whole.max_leaves,out.maximum_history_members))
    return fail(err,errc::overflow,0,"local experiment geometry overflows");
  out.local_nodes=doubled-1;
  // The held legacy raw ceiling is unchanged even for a narrower leaf band.
  const auto raw_ceiling=modern?out.raw_moves:uint64_t{39601};
  if(l.max_moves>raw_ceiling)return fail(err,errc::invalid_graph,l.max_moves,"local experiment raw-move ceiling is invalid");
  out.cumulative_trials=l.max_trials;
  return trial_bound(p,p.whole.max_leaves,out.per_locus_trials,err);
}
}

bool rs_moderate_locus_policy(uint64_t max_loci,rs_context_limits kernel,
    rs_locus_trajectory_limits& out,error& err) noexcept {
  rs_locus_trajectory_limits p{};p.domain=rs_locus_search_domain::whole_locus;
  p.endpoint_storage=rs_locus_endpoint_storage::owned_local;p.experiment=rs_locus_experiment_kind::moderate;
  p.max_loci=max_loci;p.whole={101,300,2};p.search.starts=10;p.search.max_sweeps=3;p.search.perturbations=16;
  p.search.max_keys=128;p.search.max_donors=16;p.search.local.kernel=kernel;
  p.search.local.max_nodes=100000;
  uint64_t nodes{};
  if(!checked_mul(p.whole.max_leaves,2,nodes)||!nodes||!checked_mul(nodes-1,nodes-1,p.search.local.max_moves))
    return fail(err,errc::overflow,0,"moderate preset raw geometry overflows");
  p.search.local.max_trials=rs_local_contributor_detail::experiment_trial_ceiling;p.search.local.cut_batch=8;
  rs_local_experiment_geometry geometry{};
  if(!rs_local_contributor_detail::policy_geometry(p,geometry,err))return false;
  p.search.local.max_moves=geometry.raw_moves;out=p;return true;
}

bool rs_large_locus_policy(uint64_t max_loci,rs_context_limits kernel,
    rs_locus_trajectory_limits& out,error& err) noexcept {
  rs_locus_trajectory_limits p{};p.domain=rs_locus_search_domain::whole_locus;
  p.endpoint_storage=rs_locus_endpoint_storage::owned_local;p.experiment=rs_locus_experiment_kind::large;
  p.max_loci=max_loci;p.whole={301,1300,2};p.search.starts=10;p.search.max_sweeps=3;p.search.perturbations=16;
  p.search.max_keys=128;p.search.max_donors=16;p.search.local.kernel=kernel;
  p.search.local.max_nodes=100000;
  uint64_t nodes{};
  if(!checked_mul(p.whole.max_leaves,2,nodes)||!nodes||!checked_mul(nodes-1,nodes-1,p.search.local.max_moves))
    return fail(err,errc::overflow,0,"large preset raw geometry overflows");
  p.search.local.max_trials=rs_local_contributor_detail::experiment_trial_ceiling;p.search.local.cut_batch=8;
  rs_local_experiment_geometry geometry{};
  if(!rs_local_contributor_detail::policy_geometry(p,geometry,err))return false;
  p.search.local.max_moves=geometry.raw_moves;out=p;return true;
}

bool rs_local_domain::inspect_policy(rs_locus_trajectory_limits& policy,rs_local_experiment_geometry& geometry,error& err) const noexcept {
  if(!data_)return fail(err,errc::invalid_graph,0,"local experiment owner is unavailable");
  rs_local_experiment_geometry checked{};
  if(!rs_local_contributor_detail::policy_geometry(data_->cursor.policy,checked,err))return false;
  policy=data_->cursor.policy;policy.search.local.kernel.cancellation={};geometry=checked;return true;
}
bool rs_local_domain::inspect_trials(rs_local_trial_accounting& report,error& err) const noexcept {
  err={};
  if(!data_)return fail(err,errc::invalid_graph,0,"trial inspection needs a current owner");
  const auto& history=data_->refinement;
  if(!history.trials_known)
    return fail(err,errc::unsupported,0,"actual trial history is unavailable in this imported owner");
  rs_local_trial_accounting staged{};
  staged.acquisition_trials=history.acquisition_trials;
  staged.refinement_candidates=history.summary.candidates_scored;
  staged.refinement_seed_evaluations=history.summary.seed_evaluations;
  if(!checked_add(staged.acquisition_trials,staged.refinement_candidates,staged.joint_trials)||
     !checked_add(staged.joint_trials,staged.refinement_seed_evaluations,staged.joint_trials))
    return fail(err,errc::overflow,0,"actual owner joint trial history overflows");
  staged.joint_ceiling=rs_local_contributor_detail::experiment_joint_ceiling(data_->cursor.policy);
  report=staged;return true;
}

bool rs_local_domain::initialize_experiment(const rs_fold& carrier,const rs_conditional_port_spec* plan,size_t plan_count,
    rs_chart_band band,uint64_t primary,const uint64_t* protected_cuts,size_t protected_count,uint64_t seed,
    rs_locus_trajectory_limits policy,rs_local_domain_allowances allowances,rs_local_domain_budgets budgets,
    const load_options& output,rs_local_domain_metrics& report,error& err) noexcept {
  return initialize_experiment_selected(carrier,plan,plan_count,band,primary,protected_cuts,protected_count,
    seed,policy,allowances,budgets,output,report,err,allowances.work_spent,
    rs_local_contributor_detail::experiment_work_ceiling);
}
bool rs_local_domain_access::initialize_experiment(rs_local_domain& owner,const rs_fold& carrier,
    const rs_conditional_port_spec* plan,size_t plan_count,rs_chart_band band,uint64_t primary,
    const uint64_t* protected_cuts,size_t protected_count,uint64_t seed,rs_locus_trajectory_limits policy,
    rs_local_domain_allowances allowances,rs_local_domain_budgets budgets,const load_options& output,
    rs_local_domain_metrics& report,error& err,uint64_t operation_entry,uint64_t operation_limit) noexcept {
  return owner.initialize_experiment_selected(carrier,plan,plan_count,band,primary,protected_cuts,protected_count,
    seed,policy,allowances,budgets,output,report,err,operation_entry,operation_limit);
}
bool rs_local_domain::initialize_experiment_selected(const rs_fold& carrier,const rs_conditional_port_spec* plan,
    size_t plan_count,rs_chart_band band,uint64_t primary,const uint64_t* protected_cuts,size_t protected_count,
    uint64_t seed,rs_locus_trajectory_limits policy,rs_local_domain_allowances allowances,
    rs_local_domain_budgets budgets,const load_options& output,rs_local_domain_metrics& report,error& err,
    uint64_t operation_entry,uint64_t operation_limit) noexcept {
  report={};report.allowances=allowances;
  if(data_||!rs_local_contributor_detail::is_fresh_experiment(policy.experiment)||
     !rs_local_domain_access::generation_available(*this,err)||!rs_local_domain_access::valid_budgets(budgets,output,err))
    return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"new experiment needs an empty owner and explicit fresh profile");
  rs_local_experiment_geometry geometry{};
  if(!rs_local_contributor_detail::policy_geometry(policy,geometry,err))return false;
  const auto* anchor=carrier.node(primary);
  if(!carrier.usable()||!anchor||!anchor->clade.count||anchor->clade.count>=carrier.observations().leaf_count()||
     (!protected_cuts&&protected_count))
    return fail(err,errc::invalid_graph,primary,"new experiment needs an explicit proper primary and valid protection");
  if(rs_local_contributor_detail::experiment_profile(policy.experiment).large){
    const bool scaffold=policy.experiment==rs_locus_experiment_kind::scaffold;
    if(band.min_leaves<(scaffold?2u:101u)||band.min_leaves>band.max_leaves||
       band.max_leaves>(scaffold?carrier.observations().leaf_count()-1:1300))
      return fail(err,errc::invalid_graph,0,"experiment PLAN band exceeds its declared profile geometry");
    if(carrier.node_count()>policy.search.local.max_nodes||carrier.observations().class_count()>policy.search.local.kernel.max_classes)
      return fail(err,errc::resource_limit,carrier.node_count(),"large experiment carrier exceeds held source-node or class policy");
  }
  const auto cumulative_ceiling=rs_local_contributor_detail::experiment_cumulative_ceiling(policy.experiment);
  if(!allowances.work_limit||allowances.work_limit>cumulative_ceiling||
     allowances.work_spent>allowances.work_limit||!allowances.persistence_limit||
     allowances.persistence_limit>cumulative_ceiling||allowances.persistence_spent>allowances.persistence_limit)
    return fail(err,errc::invalid_graph,0,"new experiment needs explicit cumulative allowances");
  if(!operation_limit||operation_limit>rs_local_contributor_detail::experiment_work_ceiling||
     operation_entry>allowances.work_spent||allowances.work_spent-operation_entry>operation_limit)
    return fail(err,errc::resource_limit,0,"new experiment exhausted its operation allowance");
  memory_budget* roles[]{budgets.controller,budgets.domain,budgets.observations,budgets.context,
    budgets.local_owner,budgets.scratch,budgets.primary,budgets.alternate};
  uint64_t before[8]{};for(unsigned i=0;i<8;++i)before[i]=roles[i]->tracked_copy_bytes();
  const auto entry=allowances.work_spent;
  bool initialized{};
  {
    rs_conditional_chart_builder bootstrap;rs_part_family_limits limits{};
    limits.kernel=policy.search.local.kernel;
    const auto remaining=allowances.work_limit-allowances.work_spent;
    if(limits.kernel.work.max_work>remaining)limits.kernel.work.max_work=remaining;
    const auto operation_left=operation_limit-(allowances.work_spent-operation_entry);
    if(limits.kernel.work.max_work>operation_left)limits.kernel.work.max_work=operation_left;
    rs_conditional_chart_update_metrics built{};
    const bool ready=bootstrap.initialize(carrier,nullptr,0,plan,plan_count,band,*budgets.domain,*budgets.scratch,limits,built,err);
    const bool charged=built.update.work<=remaining&&built.update.work<=operation_left;
    if(charged)allowances.work_spent+=built.update.work;
    else fail(err,errc::overflow,built.update.work,"new experiment bootstrap exceeded W");
    report.allowances=allowances;report.work=allowances.work_spent-entry;report.cancelled=built.update.cancelled;
    if(ready&&charged){
      initialized=initialize_selected(true,bootstrap,carrier,primary,protected_cuts,protected_count,seed,
        policy,allowances,budgets,output,report,err,operation_entry,operation_limit);
      // Early validation can fail before common initialization installs its
      // report. The already executed bootstrap is nevertheless spent.
      if(report.allowances.work_spent<allowances.work_spent)report.allowances=allowances;
    }
    // Temporary logical/fragment owners retire before final current metrics.
    bootstrap.reset();
  }
  uint64_t copies{};
  for(unsigned i=0;i<8;++i){const auto now=roles[i]->tracked_copy_bytes();
    if(now<before[i]||!checked_add(copies,now-before[i],copies)){
      if(data_)reset();
      fail(err,errc::overflow,0,"new experiment copy observation overflows");
      report.ready=report.retained=report.published=false;report.outcome=rs_local_spr_outcome::unavailable;
      report.stop_error=err;report.work=report.allowances.work_spent-entry;return false;
    }
  }
  if(!initialized){report.copy_bytes=copies;report.work=report.allowances.work_spent-entry;return false;}
  data_->progress.copy_bytes=copies;
  rs_local_domain_access::refresh(*data_);report=data_->progress;
  report.work=report.allowances.work_spent-entry;return true;
}
} // namespace ogi_phylo
