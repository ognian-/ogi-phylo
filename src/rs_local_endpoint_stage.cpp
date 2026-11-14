#include "rs_local_endpoint_stage_internal.hpp"

namespace ogi_phylo::rs_local_contributor_detail {
// The selection-producing merge is the existing compiled value operation;
// avoid importing domain/search ownership into this structural staging leaf.
bool merge_with_selection(const values&,const values&,values&,memory_budget&,rs_context_limits,
    metrics&,buffer<uint64_t>&,bool&,uint64_t,buffer<rs_conditional_chart_choice>&,memory_budget&,error&) noexcept;

bool stage_endpoint(const values& model,const rs_fold& carrier,uint64_t cut,const endpoint& endpoint,
    values& out,memory_budget& query,buffer<uint64_t>& changed,bool& outside,
    endpoint_stage_control control,endpoint_stage_metrics& report,error& err,
    endpoint_stage_selection selection) noexcept {
  report={};
  if(!control.limits||!control.absorb||
     (selection.root!=none&&(!selection.word||!selection.owner)))
    return fail(err,errc::invalid_graph,cut,"endpoint staging needs synchronous limits/accounting and complete selection storage");
  const auto at=[&](endpoint_stage_phase phase,bool completed=false) noexcept {
    report.phase=phase;report.phase_completed=completed;
    if(control.phase)control.phase(control.context,phase,completed);
  };
  const auto absorb=[&](uint64_t work,bool cancelled) noexcept {
    report.cancelled|=cancelled;
    const bool counted=checked_add(report.work,work,report.work);
    const bool charged=control.absorb(control.context,work,cancelled);
    if(!counted)
      return fail(err,errc::overflow,work,"endpoint staging WORK overflows");
    return charged;
  };
  at(endpoint_stage_phase::endpoint_binding);
  splice replacement{query};bool stopped{};
  const bool spliced=replacement.initialize(carrier,cut,endpoint,control.limits(control.context),
      report.splice_work,stopped,err);
  if(!absorb(report.splice_work,stopped)||!spliced)return false;
  at(endpoint_stage_phase::endpoint_binding,true);

  at(endpoint_stage_phase::projection);
  values proposal{out.memory};
  const bool projected=project(model,replacement,proposal,query,control.limits(control.context),report.projection,err);
  if(!absorb(report.projection.work,report.projection.cancelled)||!projected)return false;
  at(endpoint_stage_phase::projection,true);

  at(endpoint_stage_phase::merge);
  const bool merged=selection.root==none?
    merge(model,proposal,out,query,control.limits(control.context),report.merge,changed,outside,err):
    merge_with_selection(model,proposal,out,query,control.limits(control.context),report.merge,changed,outside,
      selection.root,*selection.word,*selection.owner,err);
  if(!absorb(report.merge.work,report.merge.cancelled)||!merged)return false;
  at(endpoint_stage_phase::merge,true);report.completed=true;return true;
}
}
