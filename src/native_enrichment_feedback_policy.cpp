#include <ogi_phylo/native_enrichment_feedback.hpp>

namespace ogi_phylo {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
bool finite(uint64_t value) noexcept {return value&&value!=none;}
uint64_t smaller(uint64_t a,uint64_t b) noexcept {return a<b?a:b;}

// Checked ceiling of VALUE*NUMERATOR/DENOMINATOR. Splitting VALUE first
// avoids a large intermediate for the ordinary bounded graph-size ratios.
bool scale_cost(uint64_t value,uint64_t numerator,uint64_t denominator,uint64_t& out,error& err) noexcept {
  uint64_t whole{},fraction{},rounded{},result{};
  if(!denominator||!checked_mul(value/denominator,numerator,whole)||
     !checked_mul(value%denominator,numerator,fraction)||
     !checked_add(fraction/denominator,uint64_t(bool(fraction%denominator)),rounded)||
     !checked_add(whole,rounded,result))
    return fail(err,errc::overflow,value,"enrichment feedback cost projection overflows");
  out=result;return true;
}
bool mode_valid(native_enrichment_feedback_mode mode) noexcept {
  return unsigned(mode)<=unsigned(native_enrichment_feedback_mode::steer);
}
bool next_valid(const native_enrichment_round_policy& next,error& err) noexcept {
  if(!finite(next.selection.max_selected)||next.selection.max_selected>native_context_portfolio_capacity||
     next.context.outcomes.max_count>native_context_max_outcomes||
     next.retained_enrichment.portfolio.region.enrichment.outcomes.max_count>native_context_max_outcomes||
     next.selection.preferences.count>native_chart_part_capacity||
     next.selection.preferences.exploration_slots>native_chart_part_capacity||
     next.selection.preferences.parent_count>native_chart_part_parent_capacity||
     (next.selection.preferences.parent_count&&!finite(next.selection.preferences.max_parent_leaves))||
     (!next.selection.preferences.source&&(next.selection.preferences.count||next.selection.preferences.parent_count)))
    return fail(err,errc::invalid_graph,0,"enrichment feedback needs captured finite selection and retention counts");
  return true;
}
bool same_preferences(const native_context_selection_preferences& a,const native_context_selection_preferences& b) noexcept {
  if(a.source!=b.source||a.count!=b.count||a.exploration_slots!=b.exploration_slots||a.parent_count!=b.parent_count)return false;
  for(uint64_t i=0;i<a.count;++i)if(a.roots[i]!=b.roots[i])return false;
  if(a.parent_count&&a.max_parent_leaves!=b.max_parent_leaves)return false;
  for(uint64_t i=0;i<a.parent_count;++i){const auto& x=a.parents[i];const auto& y=b.parents[i];
    if(x.child!=y.child||x.parent!=y.parent||x.clade!=y.clade||x.trigger_slot!=y.trigger_slot)return false;
  }
  return true;
}
bool parent_limits_valid(const native_enrichment_parent_context_policy& p) noexcept {
  return finite(p.max_requests)&&p.max_requests<=native_chart_part_parent_capacity&&finite(p.max_parent_leaves);
}
uint64_t parent_leaf_limit(const native_enrichment_parent_context_policy& policy,const native_enrichment_round_policy& next) noexcept {
  auto cap=policy.max_parent_leaves;const auto& region=next.retained_enrichment.portfolio.region;
  const uint64_t limits[]{next.context.max_target_leaves,next.selection.extraction.max_part_leaves,
    region.extraction.max_part_leaves,region.boundary.max_target_leaves};
  for(auto limit:limits)cap=smaller(cap,limit);
  if(region.enrich)cap=smaller(cap,region.enrichment.max_target_leaves);
  return cap;
}
bool suggest_parents(const native_enrichment_parent_context_policy& policy,const native_enrichment_response_report& response,
    uint64_t nodes,native_enrichment_feedback_decision& out,error& err) noexcept {
  if(!policy.enabled||!out.response_available||!parent_limits_valid(policy))return true;
  if(response.slots>native_enrichment_response_slot_capacity)
    return fail(err,errc::invalid_graph,response.slots,"parent-context response slot extent differs");
  out.parent_context_available=true;uint64_t seen[native_enrichment_response_slot_capacity]{},count{};
  for(uint64_t i=0;i<response.slots;++i){const auto& slot=response.slot[i];
    if(!slot.complete||!slot.slot.available||!slot.slot.changed||!slot.parent_function.available||slot.parent_function.changed)continue;
    if(slot.source_root>=nodes||slot.parent>=nodes||slot.source_root==slot.parent)
      return fail(err,errc::invalid_graph,i,"parent-context response port is outside current Source");
    bool duplicate{};for(uint64_t j=0;j<count;++j)if(seen[j]==slot.parent)duplicate=true;
    if(duplicate){++out.parent_duplicates;continue;}seen[count++]=slot.parent;
    if(out.parent_suggested==policy.max_requests){++out.parent_suggestions_omitted;continue;}
    out.parent_suggestions[out.parent_suggested++]={slot.source_root,slot.parent,slot.clade,i};
  }
  return true;
}
}

bool validate_native_enrichment_feedback_policy(const native_enrichment_feedback_policy& policy,error& err) noexcept {
  if(!mode_valid(policy.mode))return fail(err,errc::invalid_graph,0,"enrichment feedback mode is invalid");
  if(policy.mode==native_enrichment_feedback_mode::off){err={};return true;}
  if(policy.max_checkpoints>8||policy.max_total_work==none||!finite(policy.every_rounds)||
     !finite(policy.work_soft_limit)||!finite(policy.peak_soft_limit)||
     !finite(policy.pressure_max_selected)||policy.pressure_max_selected>native_context_portfolio_capacity||
     policy.pressure_max_outcomes<2||policy.pressure_max_outcomes>native_context_max_outcomes||
     policy.neutral_exploration_rounds==none)
    return fail(err,errc::invalid_graph,0,"enrichment feedback limits are not finite/admissible");
  if(!validate_native_enrichment_response_limits(policy.checkpoint.response,err))return false;
  if(policy.parent_context.enabled&&policy.checkpoint.response.enabled&&policy.max_checkpoints&&policy.max_total_work&&
     policy.mode==native_enrichment_feedback_mode::steer&&!parent_limits_valid(policy.parent_context))
    return fail(err,errc::invalid_graph,0,"parent-context feedback needs bounded requests and parent leaves");
  err={};return true;
}

bool decide_native_enrichment_feedback(const native_enrichment_feedback_policy& policy,
    const native_enrichment_checkpoint_report& report,const native_enrichment_feedback_input& input,
    native_enrichment_round_policy& next,native_enrichment_feedback_decision& decision,error& err) noexcept {
  if(!validate_native_enrichment_feedback_policy(policy,err))return false;
  native_enrichment_feedback_decision out{};
  out.generation=input.candidate_generation;out.next_selected=next.selection.max_selected;
  out.next_outcomes=next.context.outcomes.max_count;out.next_seed=next.context.seed;
  out.next_explore_first=next.selection.explore_first;
  out.preferences.max_parent_leaves=policy.parent_context.max_parent_leaves;
  if(policy.mode==native_enrichment_feedback_mode::off||!policy.max_checkpoints||!policy.max_total_work){
    out.reason=policy.mode==native_enrichment_feedback_mode::off?native_enrichment_feedback_reason::off:native_enrichment_feedback_reason::unknown;
    decision=out;err={};return true;
  }
  if(unsigned(report.status)>unsigned(native_enrichment_checkpoint_status::invalid))
    return fail(err,errc::invalid_graph,0,"enrichment feedback checkpoint status is invalid");
  if(report.status==native_enrichment_checkpoint_status::invalid)
    return fail(err,errc::invalid_graph,report.problem.offset,"enrichment feedback refuses an invalid checkpoint");
  if(report.cost_complete&&report.censored)
    return fail(err,errc::invalid_graph,0,"enrichment feedback cost cannot be both complete and censored");

  const bool policy_refusal=report.status==native_enrichment_checkpoint_status::refused&&report.censored&&
    report.problem.code==errc::resource_limit&&!report.cancelled;
  if((!report.attempted&&!policy_refusal)||report.status==native_enrichment_checkpoint_status::unattempted||
     !finite(input.candidate_nodes)||!finite(input.candidate_edges))out.reason=native_enrichment_feedback_reason::unknown;
  else if(report.generation!=input.candidate_generation||report.source_nodes!=input.candidate_nodes||
          report.source_edges!=input.candidate_edges)out.reason=native_enrichment_feedback_reason::stale;
  else {
    out.current=true;
    out.cost_available=report.status==native_enrichment_checkpoint_status::exact&&report.cost_complete&&
      !report.censored&&!report.cancelled;
    if(out.cost_available){
      out.pressure=report.metered_work>=policy.work_soft_limit||report.private_peak_bytes>=policy.peak_soft_limit;
      if(out.pressure)out.reason=native_enrichment_feedback_reason::measured_pressure;
      uint64_t source_size{},candidate_size{};
      if(!checked_add(input.source_nodes,input.source_edges,source_size)||
         !checked_add(input.candidate_nodes,input.candidate_edges,candidate_size))
        return fail(err,errc::overflow,0,"enrichment feedback structural proxy overflows");
      if(source_size){
        const auto numerator=candidate_size>source_size?candidate_size:source_size;
        if(!scale_cost(report.metered_work,numerator,source_size,out.estimated_work,err)||
           !scale_cost(report.private_peak_bytes,numerator,source_size,out.estimated_peak_bytes,err))return false;
        // One more same-ratio structural increment is a heuristic, not a
        // frontier-width model or work/whole-peak bound.
        out.estimate_available=out.estimate_uncertain=true;
        if(!out.pressure&&(out.estimated_work>=policy.work_soft_limit||out.estimated_peak_bytes>=policy.peak_soft_limit)){
          out.pressure=true;out.reason=native_enrichment_feedback_reason::predicted_pressure;
        }
      }
    }else {
      // A paid prefix or explicit resource refusal can justify a smaller next
      // proposal. It supplies no estimate of the completed checkpoint's cost.
      out.pressure=report.problem.code==errc::resource_limit||report.publication_error.code==errc::resource_limit||
        report.metered_work>=policy.work_soft_limit||report.private_peak_bytes>=policy.peak_soft_limit;
      out.reason=out.pressure?native_enrichment_feedback_reason::censored_pressure:native_enrichment_feedback_reason::unknown;
    }
  }
  const auto& response=report.response;
  out.response_available=out.current&&policy.checkpoint.response.enabled&&report.current_source_ready&&
    input.candidate_source&&response.source_binding==input.candidate_source&&response.available&&
    response.baseline_available&&response.source_bound&&response.pattern_bound&&response.complete&&!response.capped&&!response.cancelled;
  if(out.response_available){
    if(response.preferences>native_enrichment_response_preference_capacity||response.preferences>native_chart_part_capacity)
      return fail(err,errc::invalid_graph,response.preferences,"enrichment feedback response preference extent differs");
    for(uint64_t i=0;i<response.preferences;++i){
      if(response.preference[i].source_root>=input.candidate_nodes)
        return fail(err,errc::invalid_graph,i,"enrichment feedback response preference is outside current Source");
      for(uint64_t j=0;j<i;++j)if(response.preference[i].source_root==response.preference[j].source_root)
        return fail(err,errc::invalid_graph,i,"enrichment feedback response preferences are duplicated");
    }
  }
  if(!suggest_parents(policy.parent_context,response,input.candidate_nodes,out,err))return false;
  if(policy.mode!=native_enrichment_feedback_mode::steer){
    out.reason=policy.mode==native_enrichment_feedback_mode::off?native_enrichment_feedback_reason::off:native_enrichment_feedback_reason::observe;
    decision=out;err={};return true;
  }
  const bool response_control=out.response_available&&!next.selection.explore_first;
  const auto parent_leaves=parent_leaf_limit(policy.parent_context,next);
  const bool parent_control=out.parent_context_available&&out.parent_suggested&&!out.pressure&&response_control&&
    !next.eager_reference&&next.targets.max_targets>=2&&next.selection.max_selected>=2&&next.selection.candidates.max_parts>=2&&
    next.selection.max_attempts>=2&&finite(parent_leaves);
  const bool response_steering=response_control&&(response.preferences||
    (next.selection.max_selected==1&&policy.checkpoint.response.exploration_slots)||parent_control);
  if(!out.current||(!out.pressure&&!response_steering)){decision=out;err={};return true;}
  if(!next_valid(next,err))return false;
  if(input.before_best==none||input.candidate_best==none||input.neutral_exploration_spent==none)
    return fail(err,errc::invalid_graph,0,"enrichment feedback requires checked best values and a finite exploration debit");

  auto proposed=next;
  auto& retained=proposed.retained_enrichment.portfolio.region.enrichment;
  if(out.pressure){
    proposed.selection.max_selected=smaller(proposed.selection.max_selected,policy.pressure_max_selected);
    if(proposed.selection.max_selected==1)proposed.selection.explore_first=true;
    proposed.context.outcomes.max_count=smaller(proposed.context.outcomes.max_count,policy.pressure_max_outcomes);
    retained.outcomes.max_count=smaller(retained.outcomes.max_count,policy.pressure_max_outcomes);
  }
  if(response_control){
    if(response.preferences||parent_control){
      auto& preferences=proposed.selection.preferences;preferences={};preferences.source=input.candidate_source;
      preferences.count=response.preferences;preferences.exploration_slots=policy.checkpoint.response.exploration_slots;
      for(uint64_t i=0;i<preferences.count;++i)preferences.roots[i]=response.preference[i].source_root;
      if(parent_control){
        preferences.parent_count=out.parent_suggested;preferences.max_parent_leaves=parent_leaves;
        if(!preferences.exploration_slots)preferences.exploration_slots=1;
        for(uint64_t i=0;i<preferences.parent_count;++i)preferences.parents[i]=out.parent_suggestions[i];
        out.parent_context_planned=true;
      }
      out.preferences=preferences;
      if(!preferences.parent_count)out.preferences.max_parent_leaves=policy.parent_context.max_parent_leaves;
    }
    // A one-carrier round cannot reserve a second selected slot. Alternate the
    // captured deterministic seeded route even when a complete response was
    // blocked at the parent, without enlarging the ranked prefix.
    if(proposed.selection.max_selected==1&&policy.checkpoint.response.exploration_slots)
      proposed.selection.explore_first=bool(input.next_seed&1);
    out.response_preferred=response.preferences&&!proposed.selection.explore_first;
    if(out.response_preferred)out.reason=native_enrichment_feedback_reason::propagated_response;
    else if(out.parent_context_planned)out.reason=native_enrichment_feedback_reason::parent_context;
  }
  proposed.selection.seed=proposed.context.seed=retained.seed=input.next_seed;
  out.next_selected=proposed.selection.max_selected;out.next_outcomes=proposed.context.outcomes.max_count;out.next_seed=input.next_seed;
  out.next_explore_first=proposed.selection.explore_first;
  out.steered=out.next_selected!=next.selection.max_selected||out.next_outcomes!=next.context.outcomes.max_count||
    out.next_explore_first!=next.selection.explore_first||
    retained.outcomes.max_count!=next.retained_enrichment.portfolio.region.enrichment.outcomes.max_count||
    !same_preferences(proposed.selection.preferences,next.selection.preferences)||
    proposed.selection.seed!=next.selection.seed||proposed.context.seed!=next.context.seed||
    retained.seed!=next.retained_enrichment.portfolio.region.enrichment.seed;
  if(out.pressure&&input.candidate_best==input.before_best){
    if(input.neutral_exploration_spent<policy.neutral_exploration_rounds){
      out.spend_neutral_exploration=true;out.reason=native_enrichment_feedback_reason::neutral_exploration;
    }else {out.defer_neutral=true;out.reason=native_enrichment_feedback_reason::neutral_defer;}
    out.steered=true;
  }
  next=proposed;decision=out;err={};return true;
}
} // namespace ogi_phylo
