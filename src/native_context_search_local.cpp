#include "native_context_search_internal.hpp"
namespace ogi_phylo::native_context_detail {
namespace {
bool finite(uint64_t value) noexcept {return value&&value!=none;}
bool poison(error value) noexcept {return value.code==errc::invalid_graph||value.code==errc::malformed||value.code==errc::overflow;}
}
bool search_context_local(const state& prepared,const native_context_boundary* scope,memory_budget& owner,memory_budget& scratch,
    native_context_limits limits,native_context_warm_starts warm,native_context_local_policy policy,
    native_context_local_report& local,error& err,ogi::stop_token stop) noexcept {
  local=native_context_local_report{};err={};auto& report=local.search;const auto* shared=prepared.shared_witness;
  if(!scope||!prepared.report.prepared||!policy.sink||limits.outcome_sink||&owner==&scratch||
     &owner==prepared.witness.memory||&scratch==prepared.witness.memory||&owner==&prepared.owner||&scratch==&prepared.owner||
     (shared&&(&owner==&shared->owner||&scratch==&shared->owner))||!finite(owner.limit())||!finite(scratch.limit())||
     unsigned(limits.engine)>unsigned(native_context_engine::incremental)||limits.starts>native_context_max_starts||limits.rounds==none||
     !finite(limits.sampled_targets)||!finite(limits.max_target_leaves)||!finite(limits.max_nodes)||!finite(limits.max_classes)||
     !finite(limits.max_work)||!finite(limits.max_trials)||!finite(limits.max_accepts)||!finite(limits.max_nni_steps)||limits.max_scan_ns==none||
     warm.count>native_context_max_warm_candidates||warm.max_admitted>native_context_max_warm_starts||warm.max_regret==none||(warm.count&&!warm.candidates)||
     (policy.capture.max_candidates&&limits.outcomes.max_count>1&&(!finite(policy.capture.max_candidates)||!finite(policy.capture.max_work)||policy.capture.max_regret==none)))
    return fail(err,errc::invalid_graph,0,"local context search needs a sink, finite operative limits and distinct call ownership");
  uint64_t extent=prepared.slots,extra{};
  if(!checked_mul(prepared.leaf_ids.size(),2,extra))return fail(err,errc::overflow,0,"local context seed extent overflows");
  for(uint64_t input=0;input<warm.count;++input){
    const auto* candidate=warm.candidates[size_t(input)];uint64_t slots{};
    if(!candidate||!candidate->finalized||!candidate->memory||candidate->memory==&owner||candidate->memory==&scratch)
      return fail(err,errc::invalid_graph,input,"local context warm input has invalid or aliased ownership");
    if(candidate->nodes.size()>limits.max_nodes)return fail(err,errc::resource_limit,input,"local context warm node cap exceeded");
    if(!checked_add(candidate->nodes.size(),extra,slots)||slots>__SIZE_MAX__)return fail(err,errc::overflow,input,"local context warm extent overflows");
    if(slots>extent)extent=slots;
  }
  local.attempted=report.attempted=true;report.reused_whole_observations=report.reused_outside=true;const auto began=clock_ns();
  struct footer {
    native_context_local_report& local;error& err;ogi::stop_token stop;uint64_t began;
    ~footer(){local.cancelled=local.search.cancelled||stop.stop_requested();local.search.total_ns=clock_ns()-began;
      if(!local.local_ready&&local.search.stop==native_context_stop::none)local.search.stop=local.cancelled?native_context_stop::cancelled:err.code==errc::resource_limit?native_context_stop::memory_limit:native_context_stop::invalid;}
  } elapsed{local,err,stop,began};
  state search{prepared.witness,prepared.target,owner,scratch,limits,report,err,stop};
  struct retention_cleanup {
    state& search;
    ~retention_cleanup(){if(search.report.outcomes.enabled){const auto before=clock_ns();search.outcomes.release(search);search.report.outcomes.retention_ns+=clock_ns()-before;}}
  } retire{search};
  search.prepared_source=&prepared;search.warm_plan=warm;search.local_policy=policy;search.local_report=&local;
  local.capture.enabled=policy.capture.max_candidates&&limits.outcomes.max_count>1;
  const auto before=clock_ns();
  if(!search.prepare_search(extent)){report.prepare_ns=clock_ns()-before;report.stop_error=err;return false;}
  search.preparing=true;const bool warmed=search.prepare_warm();search.preparing=false;
  report.prepare_ns=clock_ns()-before;report.stop_error=err;
  if(!warmed){
    if(stop.stop_requested()){search.halted=report.cancelled=true;report.stop=native_context_stop::cancelled;}
    else if(err.code==errc::resource_limit&&!search.halted){search.halted=true;report.stop=native_context_stop::memory_limit;}
    if(!search.halted||report.cancelled)return false;
  }
  bool searched{};
  if(warmed){
    const auto scan_began=clock_ns();searched=search.search();const auto duration=clock_ns()-scan_began;
    report.search_ns=duration>=report.outcomes.retention_ns?duration-report.outcomes.retention_ns:0;report.stop_error=err;
  }
  if(report.cancelled||stop.stop_requested()||(!searched&&!search.halted)||(!search.halted&&err.code!=errc::none))return false;
  search.outcomes.finish(search);
  if(poison(report.outcomes.retention_error)||poison(local.capture.problem)){
    err=poison(report.outcomes.retention_error)?report.outcomes.retention_error:local.capture.problem;
    report.completed=false;report.stop=native_context_stop::invalid;report.stop_error=err;return false;
  }
  if(stop.stop_requested()){report.cancelled=true;report.stop=native_context_stop::cancelled;return fail(err,errc::unsupported,report.work,"local context delivery cancelled");}
  native_context_local_topology rows[native_context_max_outcomes]{};
  rows[0]={.scope=scope,.nodes=search.best_nodes.data(),.node_count=search.best_nodes.size(),.root=search.best_root,
    .contextual_total=search.best_score,.origin=native_context_local_origin::primary,.stop=report.stop};
  size_t count=1;
  for(uint64_t j=0;j<search.outcomes.selected_count;++j){
    const auto index=search.outcomes.selected[j];const auto& retained=search.outcomes.records[index];const auto& provenance=retained.provenance;
    rows[count++]={.scope=scope,.nodes=search.outcomes.topologies.data()+index*search.outcomes.slots,.node_count=size_t(search.outcomes.slots),
      .root=retained.root,.contextual_total=provenance.score,.start=provenance.start,.step=provenance.step,.generator_seed=provenance.generator_seed,
      .separation=provenance.separation,.origin=retained.local_origin,.stop=provenance.stop,.completed=provenance.completed,
      .complete_neighborhood=provenance.complete_neighborhood,.sampled_no_gain=provenance.sampled_no_gain};
  }
  local.primary_q=report.score=search.best_score;local.local_ready=true;local.offered=count;
  error response_error{};
  (void)capture_context_responses(prepared,scope,{rows,count},policy.response_capture,local.response_capture,response_error,stop);
  if(local.response_capture.invalid){
    err=response_error;local.local_ready=false;report.completed=false;report.stop=native_context_stop::invalid;report.stop_error=err;return false;
  }
  if(stop.stop_requested()){report.cancelled=true;report.stop=native_context_stop::cancelled;return fail(err,errc::unsupported,report.work,"local context delivery cancelled after response capture");}
  local.sink_called=true;
  error sink_error{};const auto delivery_began=clock_ns();
  const bool received=policy.sink(policy.context,{rows,count},sink_error);local.delivery_ns=clock_ns()-delivery_began;
  if(!received){local.sink_error=sink_error.code==errc::none?error{errc::io,0,"local context sink refused"}:sink_error;err=local.sink_error;return false;}
  local.sink_succeeded=true;local.delivered=count;
  if(stop.stop_requested()){report.cancelled=true;report.stop=native_context_stop::cancelled;return fail(err,errc::unsupported,report.work,"local context delivery cancelled after sink");}
  err={};return true;
}
} // namespace ogi_phylo::native_context_detail
