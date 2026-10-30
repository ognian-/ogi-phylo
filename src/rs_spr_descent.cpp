#include <ogi_phylo/rs_spr.hpp>
#include "rs_fold_internal.hpp"
#include "rs_context_internal.hpp"

namespace ogi_phylo {
namespace {
bool descent_add(uint64_t& value,uint64_t count,error& err) noexcept {
  uint64_t next{};
  if(!checked_add(value,count,next))return fail(err,errc::overflow,0,"RS SPR descent counter overflows");
  value=next;return true;
}
}
rs_spr_descent_outcome rs_fold::spr_descent_from(const rs_fold& source,const load_options& primary,
    memory_budget& alternate,memory_budget& query,rs_spr_descent_limits limits,
    rs_spr_descent_metrics& report,error& err) noexcept {
  using outcome=rs_spr_descent_outcome;using stop=rs_spr_descent_stop;
  report={};
  const auto unavailable=[&]() noexcept {
    report.status=err.code==errc::resource_limit?rs_status::incomplete:
      err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
    report.stop=report.cancelled?stop::cancelled:err.code==errc::resource_limit?stop::resource_limit:stop::invalid;
    report.stop_error=err;report.score=report.ua_score=0;
    return outcome::unavailable;
  };
  if(attempted_){fail(err,errc::invalid_graph,0,"RS SPR descent output initialized twice");return unavailable();}
  attempted_=true;
  if(!source.usable()||source.metrics().root_union){
    fail(err,errc::unsupported,0,"RS SPR descent needs a ready fixed binary carrier");return unavailable();}
  const auto* observation_memory=source.storage_->observation_owner_->memory_;
  if(!primary.memory||primary.memory==&alternate||primary.memory==&query||&alternate==&query||
     primary.memory==source.storage_->memory_||&alternate==source.storage_->memory_||&query==source.storage_->memory_||
     primary.memory==observation_memory||&alternate==observation_memory||&query==observation_memory){
    fail(err,errc::invalid_graph,0,"RS SPR descent needs two private persistent outputs and a private query budget");return unavailable();}
  report.nodes=source.node_count();report.classes=source.observations().class_count();
  report.sites=source.observations().site_count();report.logical_leaves=source.observations().leaf_count();
  const auto& sweep=limits.sweep;
  rs_context_limits kernel_limits{.work=sweep.work,.max_classes=sweep.max_classes,.tile_classes=sweep.tile_classes,.cancellation=sweep.cancellation};
  rs_context_detail::meter work{kernel_limits,report.work,report.cancelled,err};
  const auto prepare_begin=report.work;
  const bool prepared=[&]() noexcept {
    if(!work.take())return false;
    if(!limits.max_sweeps||!sweep.tile_classes)return fail(err,errc::invalid_graph,0,"RS SPR descent sweep count and tile width must be positive");
    if(sweep.reuse_inside&&(!sweep.cut_batch||sweep.cut_batch>64))
      return fail(err,errc::invalid_graph,sweep.cut_batch,"RS SPR descent reuse cut batch must be 1..64");
    if(report.classes>sweep.max_classes)return fail(err,errc::resource_limit,report.classes,"RS SPR descent class limit reached");
    if(primary.root_boundary.storage||primary.root_boundary.genome.id||primary.root_boundary.genome.count)
      return fail(err,errc::unsupported,0,"RS SPR descent keeps the original fixed-reference UA");
    rs_context_detail::fixed_tree tree{query};
    if(!rs_context_detail::prepare_tree(source,source.root(),source.root(),tree,work))return false;
    if(tree.nodes.size()!=report.nodes)return fail(err,errc::invalid_graph,0,"RS SPR descent carrier contains unreachable forms");
    for(const auto& node:tree.nodes){
      if(!work.take())return false;
      if(node.logical_leaf==__UINT64_MAX__&&node.child_count!=2)
        return fail(err,errc::unsupported,node.source,"RS SPR descent requires binary free forms");
    }
    return work.take(0);
  }();
  report.prepare_work=report.work-prepare_begin;
  if(!prepared)return unavailable();
  report.prepared=true;
  // Precharge initial share/publication admission. A seed completed exactly
  // at the cumulative work ceiling can still become a retained checkpoint.
  if(!work.take())return unavailable();
  ++report.controller_work;
  rs_score_metrics seed{};const auto seed_begin=report.work;
  const bool seeded=source.score({sweep.work.max_work-report.work},seed,err,&query);
  if(!descent_add(report.work,seed.work,err))return unavailable();
  report.seed_work=report.work-seed_begin;
  if(report.work>sweep.work.max_work){fail(err,errc::overflow,0,"RS SPR descent seed work exceeds cumulative cap");return unavailable();}
  if(!seeded)return unavailable();
  report.seed_verified=true;report.seed_score=seed.score;report.seed_ua_score=seed.ua_score;
  uint64_t current_score=seed.score,current_ua=seed.ua_score,budget=0;
  rs_fold current{};
  if(!current.share_from(source,err))return unavailable();
  const auto publish=[&](outcome result,stop reason) noexcept {
    storage_=current.storage_;current.storage_=nullptr;
    report.outcome=result;report.status=result==outcome::retained_incomplete?rs_status::incomplete:rs_status::complete;
    report.stop=reason;report.retained=true;report.retained_is_seed=report.improvements==0;
    report.retained_budget=budget;report.score=current_score;report.ua_score=current_ua;
    report.completed=result==outcome::plateau||result==outcome::no_eligible;
    report.plateau=result==outcome::plateau;report.no_eligible=result==outcome::no_eligible;
    if(result==outcome::retained_incomplete){report.stop_error=err;err={};}
    return result;
  };
  for(;;){
    if(sweep.cancellation.stop_requested()){
      report.cancelled=true;fail(err,errc::resource_limit,report.sweeps_attempted,"RS SPR descent cancelled with a verified checkpoint");
      return publish(outcome::retained_incomplete,stop::cancelled);
    }
    if(report.sweeps_attempted==limits.max_sweeps){
      fail(err,errc::resource_limit,report.sweeps_attempted,"RS SPR descent sweep limit reached with a verified checkpoint");
      return publish(outcome::retained_incomplete,stop::sweep_limit);
    }
    // Charge controller admission/handoff BEFORE every attempt, including
    // failed attempts. The unchanged kernel receives the exact remainder.
    if(!work.take())return publish(outcome::retained_incomplete,report.cancelled?stop::cancelled:stop::resource_limit);
    if(!descent_add(report.controller_work,1,err)||!descent_add(report.sweeps_attempted,1,err))return unavailable();
    auto next_limits=sweep;next_limits.work.max_work=sweep.work.max_work-report.work;
    auto output=primary;const auto next_budget=budget==1?uint64_t{2}:uint64_t{1};
    if(next_budget==2)output.memory=&alternate;
    rs_fold next{};
    const bool completed=next.spr_sweep_from(current,output,query,next_limits,report.last_sweep,err);
    if(!descent_add(report.work,report.last_sweep.work,err)||report.work>sweep.work.max_work||
       !descent_add(report.sweep_work,report.last_sweep.work,err)||
       !descent_add(report.cuts_completed,report.last_sweep.cuts_completed,err)||
       !descent_add(report.moves_scored,report.last_sweep.moves_scored,err)||
       !descent_add(report.target_class_cells,report.last_sweep.target_class_cells,err)||
       !descent_add(report.frozen_node_class_cells,report.last_sweep.frozen_node_class_cells,err)||
       !descent_add(report.patched_node_class_cells,report.last_sweep.patched_node_class_cells,err)||
       !descent_add(report.reuse_plan_work,report.last_sweep.reuse_plan_work,err)||
       !descent_add(report.reuse_work,report.last_sweep.reuse_work,err)||
       !descent_add(report.reuse_copy_bytes,report.last_sweep.reuse_copy_bytes,err)){
      if(err.code==errc::none)fail(err,errc::overflow,0,"RS SPR descent cumulative work exceeds its cap");
      return unavailable();
    }
    report.cancelled=report.cancelled||report.last_sweep.cancelled;
    if(!completed){
      if(err.code!=errc::resource_limit)return unavailable();
      return publish(outcome::retained_incomplete,report.cancelled?stop::cancelled:stop::resource_limit);
    }
    const auto& step=report.last_sweep;
    if(!next.usable()||!step.completed||!step.verified||!step.seed_verified||step.seed_score!=current_score||step.seed_ua_score!=current_ua||
       step.score>current_score||step.improved!=(step.score<current_score)){
      fail(err,errc::invalid_graph,report.sweeps_attempted,"RS SPR descent verified sweep/current contract disagrees");return unavailable();
    }
    if(!descent_add(report.sweeps_completed,1,err))return unavailable();
    if(step.improved){
      if(!descent_add(report.improvements,1,err))return unavailable();
      auto* displaced=current.storage_;current.storage_=next.storage_;next.storage_=nullptr;
      release_backing(displaced);budget=next_budget;current_score=step.score;current_ua=step.ua_score;
    }else if(step.ua_score!=current_ua||(!step.plateau&&!step.no_eligible)||step.plateau==step.no_eligible){
      fail(err,errc::invalid_graph,report.sweeps_attempted,"RS SPR descent unchanged sweep certificate disagrees");return unavailable();
    }
    if(sweep.cancellation.stop_requested()){
      report.cancelled=true;fail(err,errc::resource_limit,report.sweeps_attempted,"RS SPR descent cancelled after a complete verified sweep");
      return publish(outcome::retained_incomplete,stop::cancelled);
    }
    if(!step.improved)return publish(step.no_eligible?outcome::no_eligible:outcome::plateau,stop::none);
  }
}
} // namespace ogi_phylo
