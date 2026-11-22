#include "native_enrichment_retained.hpp"
namespace ogi_phylo::native_context_detail {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
bool finite(uint64_t n) noexcept{return n&&n!=none;}
void narrow(uint64_t& n,uint64_t cap) noexcept {if(n>cap)n=cap;}
bool add(uint64_t& n,uint64_t more,error& err) noexcept{return checked_add(n,more,n)||fail(err,errc::overflow,0,"retained round accounting overflows");}
bool scale_add(uint64_t& n,uint64_t a,uint64_t b,error& err) noexcept {uint64_t x{};return (checked_mul(a,b,x)||fail(err,errc::overflow,0,"retained round product overflows"))&&add(n,x,err);}
}
bool prepare_retained_round_policy(const native_enrichment_round_policy& requested,native_enrichment_round_policy& result,error& err) noexcept {
 auto p=requested;const auto& c=p.context;
 if(!finite(p.targets.min_leaves)||!finite(p.targets.max_leaves)||p.targets.min_leaves>p.targets.max_leaves||
    !finite(p.targets.max_targets)||p.targets.max_targets>native_enrichment_max_targets||!finite(c.max_target_leaves)||
    !finite(c.max_nodes)||!finite(c.max_classes)||!finite(c.max_work)||c.outcome_sink||c.outcome_context||
    !finite(p.role_bytes)||!finite(p.merge_bytes)||!finite(p.aggregate_bytes)||!finite(p.retained_frame_bytes)||!finite(p.retained_check_work))
  return fail(err,errc::invalid_graph,0,"retained round needs finite operative source controls");
 auto& s=p.selection;s.seed=c.seed;s.candidates.min_leaves=p.targets.min_leaves;s.candidates.max_leaves=p.targets.max_leaves;
 narrow(s.candidates.max_leaves,c.max_target_leaves);narrow(s.max_selected,p.targets.max_targets);narrow(s.max_selected,native_chart_part_capacity);
 narrow(s.extraction.max_part_leaves,c.max_target_leaves);narrow(s.extraction.max_work,c.max_work);
 if(s.candidates.min_leaves>s.candidates.max_leaves||!finite(s.candidates.max_parts)||s.candidates.max_parts>native_chart_part_ranked_capacity||
    !finite(s.candidates.max_source_nodes)||!finite(s.candidates.max_source_edges)||!finite(s.candidates.max_work)||!finite(s.candidates.multiplicity_cap)||
    !finite(s.extraction.max_source_nodes)||!finite(s.extraction.max_source_edges)||!finite(s.extraction.max_part_nodes)||!finite(s.extraction.max_part_edges)||
    !finite(s.extraction.max_part_leaves)||!finite(s.extraction.max_work)||!finite(s.max_selected)||!finite(s.max_attempts)||s.max_attempts>native_chart_part_ranked_capacity||
    !finite(s.max_matching_work)||!finite(s.max_work)||s.preferences.count>native_chart_part_capacity||
    s.preferences.exploration_slots>native_chart_part_capacity||s.preferences.parent_count>native_chart_part_parent_capacity||
    (s.preferences.parent_count&&!finite(s.preferences.max_parent_leaves))||
    (!s.preferences.source&&(s.preferences.count||s.preferences.parent_count)))
  return fail(err,errc::invalid_graph,0,"retained structural selection policy is invalid");
 auto& e=p.retained_enrichment.portfolio.region;auto& search=e.enrichment;
 if(e.enrich&&(!finite(c.max_trials)||!finite(c.max_accepts)||!finite(c.max_nni_steps)||!finite(c.sampled_targets)||
    c.starts>native_context_max_starts||c.rounds==none||c.max_scan_ns==none||c.outcomes.max_count>native_context_max_outcomes))
  return fail(err,errc::invalid_graph,0,"retained context search source controls are invalid");
 search.seed=c.seed;search.engine=c.engine;
 narrow(search.max_target_leaves,c.max_target_leaves);narrow(search.max_nodes,c.max_nodes);narrow(search.max_classes,c.max_classes);
 narrow(search.max_work,c.max_work);narrow(search.max_trials,c.max_trials);narrow(search.max_accepts,c.max_accepts);narrow(search.max_nni_steps,c.max_nni_steps);
 narrow(search.sampled_targets,c.sampled_targets);
 if(c.starts&&(!search.starts||search.starts>c.starts))search.starts=c.starts;
 if(c.rounds&&(!search.rounds||search.rounds>c.rounds))search.rounds=c.rounds;
 if(c.max_scan_ns&&(!search.max_scan_ns||search.max_scan_ns>c.max_scan_ns))search.max_scan_ns=c.max_scan_ns;
 search.observer=c.observer;search.observer_context=c.observer_context;search.outcomes.max_count=c.outcomes.max_count;
 search.outcomes.response_diversity=p.response_diversity;
 if(search.outcomes.max_count>1){narrow(search.outcomes.max_bytes,c.outcomes.max_bytes);narrow(search.outcomes.max_work,c.outcomes.max_work);narrow(search.outcomes.max_regret,c.outcomes.max_regret);}
 narrow(e.extraction.max_part_leaves,c.max_target_leaves);narrow(e.extraction.max_work,c.max_work);
 narrow(e.boundary.max_target_leaves,c.max_target_leaves);narrow(e.boundary.max_nodes,c.max_nodes);narrow(e.boundary.max_classes,c.max_classes);
 if(s.preferences.parent_count){
  // Parent contexts have their own finite band, but inherit every existing
  // hard extraction/operative-search ceiling. The ordinary child band is unchanged.
  const uint64_t caps[]{s.extraction.max_part_leaves,e.extraction.max_part_leaves,
    e.boundary.max_target_leaves,c.max_target_leaves};
  for(auto cap:caps)narrow(s.preferences.max_parent_leaves,cap);
  if(e.enrich)narrow(s.preferences.max_parent_leaves,search.max_target_leaves);
 }
 narrow(p.retained_enrichment.portfolio.witness.max_nodes,c.max_nodes);narrow(p.retained_enrichment.portfolio.witness.max_classes,c.max_classes);
 uint64_t ignored{};
 if(!native_context_enrich_reservation(p.retained_enrichment,p.retained_frame_bytes,ignored,err)||
    !native_context_joint_reservation(p.retained_joint,1,ignored,err))return false;
 auto check=p.retained_joint;check.assignment=p.assignment;
 if(!native_context_joint_reservation(check,1,ignored,err))return false;
 result=p;err={};return true;
}
bool retained_round_reservation(const native_enrichment_round_policy& p,uint64_t family_limit,uint64_t best_limit,uint64_t& out,error& err) noexcept {
 if(!finite(family_limit)||!finite(best_limit))return fail(err,errc::invalid_graph,0,"retained outputs require finite limits");
 uint64_t enrich{},joint{},common{},stage{},session{};
 if(!native_context_enrich_reservation(p.retained_enrichment,p.retained_frame_bytes,enrich,err)||
    !native_context_joint_reservation(p.retained_joint,best_limit,joint,err))return false;
 if(!checked_add(p.retained_joint.retained_bytes,p.retained_enrichment.portfolio.shared_bytes,session))
  return fail(err,errc::overflow,0,"retained session reservation overflows");
 if(!add(session,p.role_bytes,err))return false;
 if(!checked_add(session,p.retained_frame_bytes,common))return fail(err,errc::overflow,0,"retained common reservation overflows");
 if(!add(common,family_limit,err)||!add(common,best_limit,err))return false;
 stage=enrich-p.retained_frame_bytes;const auto joined=joint-best_limit;if(joined>stage)stage=joined;
 uint64_t selector{},unions{};
 if(!checked_mul(p.role_bytes,2,selector)||!checked_add(p.merge_bytes,p.role_bytes,unions))return fail(err,errc::overflow,0,"retained stage reservation overflows");
 if(selector>stage)stage=selector;if(unions>stage)stage=unions;
 if(!add(common,stage,err))return false;
 if(common>p.aggregate_bytes)return fail(err,errc::resource_limit,common,"retained stages exceed aggregate reservation");
 out=common;err={};return true;
}
bool retained_round_work_bound(const native_enrichment_round_policy& p,uint64_t& out,error& err) noexcept {
 const auto& e=p.retained_enrichment;const auto& r=e.portfolio.region;const auto& c=r.enrichment;const auto count=p.selection.max_selected;
 uint64_t n=p.retained_check_work,local{};
 if(!add(n,r.matching_work,err))return false; // one whole-request disjoint proof
 if(!add(n,p.selection.max_work,err)||!scale_add(local,r.matching_work,2,err)||
    !scale_add(local,r.extraction.max_work,r.max_source_variants+2,err))return false;
 if(r.enrich){if(!add(n,e.portfolio.shared_work_limit,err)||!add(local,c.max_work,err))return false;
  if(c.outcomes.max_count>1&&!add(local,c.outcomes.max_work,err))return false;
  if(e.response_capture.sink){
   auto without_capture=e;without_capture.response_capture.sink=nullptr;uint64_t on{},off{};
   if(!native_context_enrich_reservation(e,p.retained_frame_bytes,on,err)||
      !native_context_enrich_reservation(without_capture,p.retained_frame_bytes,off,err))return false;
   // Optional invalid/aggregate-declined capture retains its requested/error
   // diagnostics but is not an operative delivery WORK allowance.
   if(on>off&&!add(local,e.response_capture.limits.max_work,err))return false;
  }
 }
 if(!scale_add(n,local,count,err)||!add(n,e.local_emission_work,err)||!add(n,e.composition.max_work,err)||
    !add(n,p.retained_joint.preparation_work,err)||!add(n,p.retained_joint.profile_work,err)||
    !add(n,p.retained_joint.chart.max_work,err)||!add(n,p.retained_joint.expansion_work,err))return false;
 out=n;return true;
}
bool retained_round_actual_work(const native_enrichment_round_report& r,uint64_t& out,error& err) noexcept {
 uint64_t n=r.retained_check_work;
 if(!add(n,r.selection.work,err)||!add(n,r.retained_enrichment.preparation.metered_work,err)||
    !add(n,r.retained_joint.preparation_work,err)||!add(n,r.retained_joint.profile_work,err)||
    !add(n,r.retained_joint.chart.work,err)||!add(n,r.retained_joint.expansion_work,err))return false;
 out=n;return true;
}
} // namespace ogi_phylo::native_context_detail
