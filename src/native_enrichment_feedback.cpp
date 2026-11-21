#include <ogi_phylo/native_enrichment_feedback.hpp>
#include "native_enrichment_feedback_internal.hpp"
#include <ogi_phylo/native_witness.hpp>
#include <ogi_phylo/sampling.hpp>
namespace ogi_phylo {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
bool finite(uint64_t n) noexcept {return n&&n!=none;}
bool assignment_valid(const fitch_options& p) noexcept {
 return finite(p.tile_sites)&&p.max_active_sites!=none&&p.max_node_site_work!=none&&
  unsigned(p.genome_access)<=unsigned(fitch_genome_access::stream_bulk)&&unsigned(p.emission)<=unsigned(fitch_emission::transition_journal)&&
  (p.emission!=fitch_emission::transition_journal||p.max_journal_entries!=none);
}
bool empty(const graph& g) noexcept {
 return !g.memory&&!g.finalized&&!g.nodes.size()&&!g.edges.size()&&!g.strings.size()&&!g.samples.size()&&!g.annotations.size()&&
  !g.mutations.size()&&!g.alleles.size()&&!g.incoming.size()&&!g.outgoing.size()&&!g.topological.size();
}
bool reservation_size(const native_enrichment_checkpoint_policy& p,uint64_t output,uint64_t& bytes,error& problem) noexcept {
 if(!validate_native_enrichment_response_limits(p.response,problem))return false;
 if(!finite(p.price.max_nodes)||!finite(p.price.max_edges)||!finite(p.price.max_work)||!finite(p.price.multiplicity_cap)||
    !finite(p.chart.max_nodes)||!finite(p.chart.max_edges)||!finite(p.chart.max_work)||!finite(p.chart.max_combinations)||!finite(p.chart.max_states)||!finite(p.chart.max_patterns)||
    !finite(p.frontiers.max_nodes)||!finite(p.frontiers.max_work)||!finite(p.max_work)||!finite(p.chart_bytes)||!finite(p.role_bytes)||!finite(p.aggregate_bytes)||
    (p.caller_held_bytes_known&&p.caller_held_bytes==none)||
    (output&&(!finite(output)||!finite(p.retained_bytes)||!finite(p.emission_work)||!finite(p.map_work)||!finite(p.publication_work)||!assignment_valid(p.assignment))))
  return fail(problem,errc::invalid_graph,0,"global Source checkpoint needs finite operative limits");
 uint64_t result{};
 if(!checked_add(p.chart_bytes,p.role_bytes,result)||(output&&(!checked_add(result,p.role_bytes,result)||!checked_add(result,p.retained_bytes,result)||!checked_add(result,output,result))))
  return fail(problem,errc::overflow,0,"global checkpoint reservation overflows");
 if(p.response.enabled&&!checked_add(result,p.response.max_bytes,result))return fail(problem,errc::overflow,0,"global response reservation overflows");
 bytes=result;return true;
}
native_enrichment_feedback_budget snapshot(const memory_budget& memory) noexcept {
 return {memory.limit(),memory.current(),memory.peak(),memory.scratch_peak(),memory.tracked_copy_bytes(),memory.allocation_count()};
}
void saturating(uint64_t& result,uint64_t value,bool& unknown) noexcept {
 if(result==none||value==none||!checked_add(result,value,result)){result=none;unknown=true;}
}
struct checkpoint_meter {
 native_enrichment_checkpoint_report& report;const native_enrichment_checkpoint_policy& policy;error& problem;
 uint64_t remaining() const noexcept {return policy.max_work-report.metered_work;}
 bool debit(uint64_t amount) noexcept {
  if(amount>remaining())return fail(problem,errc::invalid_graph,report.metered_work,"checkpoint phase exceeded captured remaining WORK");
  report.metered_work+=amount;return true;
 }
};
struct phase_timer {
 uint64_t& elapsed;uint64_t began{clock_ns()};bool stopped{};
 void finish() noexcept {if(!stopped){elapsed=clock_ns()-began;stopped=true;}}
 ~phase_timer(){finish();}
};
}
bool native_enrichment_checkpoint_reservation(const native_enrichment_checkpoint_policy& policy,uint64_t output,uint64_t& bytes,error& problem) noexcept {
 uint64_t required{};if(!reservation_size(policy,output,required,problem))return false;
 if(required>policy.aggregate_bytes)return fail(problem,errc::resource_limit,required,"global checkpoint exceeds aggregate private reservation");
 bytes=required;problem={};return true;
}
bool native_context_detail::checkpoint_with_resources(const graph& source,uint64_t generation,graph* output,const load_options* options,
 native_enrichment_checkpoint_policy policy,native_enrichment_checkpoint_report& report,error& problem,ogi::stop_token stop,checkpoint_resources* resources) noexcept {
 const bool requested=output!=nullptr;
 if(requested!=(options!=nullptr)||(requested&&(!options->memory||!finite(options->memory->limit())||options->memory==source.memory||output==&source||
    !empty(*output)||options->memory->current()||!finite(options->max_nodes)||!finite(options->max_edges)||!options->workers||options->workers>256||
    options->root_boundary.storage||options->root_boundary.genome.id||options->root_boundary.genome.count)))
  return fail(problem,errc::invalid_graph,0,"global checkpoint needs paired fresh output/provider options");
 const auto captured=policy.chart.cancellation;
 if(stop.stop_possible()&&captured.stop_possible()&&stop!=captured)return fail(problem,errc::invalid_graph,0,"global checkpoint cancellation tokens differ");
 if(!stop.stop_possible())stop=captured;policy.chart.cancellation=stop;
 uint64_t reservation{};if(!reservation_size(policy,requested?options->memory->limit():0,reservation,problem))return false;
 report=native_enrichment_checkpoint_report{};problem={};report.attempted=true;report.generation=generation;report.reserved_bytes=reservation;
 report.route=resources?(resources->extend?native_enrichment_checkpoint_route::retained_repair:native_enrichment_checkpoint_route::retained_initialize):native_enrichment_checkpoint_route::cold_reference;
 report.source_nodes=source.nodes.size();report.source_edges=source.edges.size();report.source_columns=source.reference_sequence.size;
 report.caller_held_bytes_known=policy.caller_held_bytes_known;report.caller_held_bytes=policy.caller_held_bytes_known?policy.caller_held_bytes:0;
 const auto began=clock_ns();
 report.owner.limit_bytes=policy.chart_bytes;report.scratch.limit_bytes=policy.role_bytes;
 if(requested){report.working.limit_bytes=policy.role_bytes;report.raw.limit_bytes=policy.retained_bytes;report.output.limit_bytes=options->memory->limit();}
 const auto& visible=resources&&resources->input?*resources->input:source;
 if(visible.memory){report.source_provider_current_bytes=visible.memory->current();report.source_provider_peak_bytes=visible.memory->peak();}
 if(!source.finalized||!source.memory){report.status=native_enrichment_checkpoint_status::invalid;fail(problem,errc::invalid_graph,0,"global checkpoint Source is not finalized ownership");report.problem=problem;report.total_ns=clock_ns()-began;return false;}
 if(reservation>policy.aggregate_bytes){report.status=native_enrichment_checkpoint_status::refused;report.censored=true;
  fail(report.problem,errc::resource_limit,reservation,"global checkpoint exceeds aggregate private reservation");report.total_ns=clock_ns()-began;return true;
 }
 memory_budget local_owner{resources?0:policy.chart_bytes},local_scratch{resources?0:policy.role_bytes},local_working{!resources&&requested?policy.role_bytes:0},local_raw{!resources&&requested?policy.retained_bytes:0};
 auto& owner=resources?resources->owner:local_owner;auto& scratch=resources?resources->scratch:local_scratch;
 auto& working=resources?resources->working:local_working;auto& raw_memory=resources?resources->raw:local_raw;
 dag_fitch_chart local_chart;auto& chart=resources?resources->chart:local_chart;
 native_enrichment_response_comparison response_comparison;
 checkpoint_meter meter{report,policy,problem};error deferred{};auto deferred_stage=native_enrichment_checkpoint_stage::none;
 const auto observe=[&]() noexcept {
  report.owner=snapshot(owner);report.scratch=snapshot(scratch);report.working=snapshot(working);report.raw=snapshot(raw_memory);
  if(requested)report.output=snapshot(*options->memory);
  uint64_t current=report.source_provider_current_bytes;bool unknown{};
  if(policy.caller_held_bytes_known)saturating(current,policy.caller_held_bytes,unknown);
  const uint64_t values[]{owner.current(),scratch.current(),working.current(),raw_memory.current(),requested?options->memory->current():0};
  for(auto bytes:values)saturating(current,bytes,unknown);
  if(resources)for(const auto* extra:resources->extra)if(extra)saturating(current,extra->current(),unknown);
  if(resources&&resources->response_memory)saturating(current,resources->response_memory->current(),unknown);
  if(unknown||current>report.coexistence_observed_peak_bytes)report.coexistence_observed_peak_bytes=current;
 };
 const auto remember=[&](error cause,bool publication=false) noexcept {
  if(deferred.code==errc::none){deferred=cause;deferred_stage=report.stage;}if(publication&&report.publication_error.code==errc::none)report.publication_error=cause;
  report.censored=true;
 };
 const auto cancelled=[&](bool publication=false) noexcept {
  if(!stop.stop_requested())return false;error cause{};fail(cause,errc::resource_limit,report.metered_work,"global checkpoint cancelled");
  remember(cause,publication);report.cancelled=true;return true;
 };
 observe();
 const bool okay=[&]() noexcept {
  if(cancelled())return true;
  report.stage=native_enrichment_checkpoint_stage::price;auto price_limits=policy.price;
  if(price_limits.max_work>meter.remaining())price_limits.max_work=meter.remaining();
  const bool priced=price_native_grammar(source,scratch,price_limits,report.price,problem,stop);
  observe();if(!meter.debit(report.price.work))return false;
  report.price_complete=priced&&report.price.completed;
  if(!priced){if(problem.code==errc::resource_limit||report.price.stop==native_grammar_price_stop::cancelled){remember(problem);report.cancelled=report.price.cancelled;return true;}return false;}
  if(cancelled())return true;
  if(!meter.remaining()){error cause{};fail(cause,errc::resource_limit,report.metered_work,"checkpoint WORK exhausted before chart preparation");remember(cause);return true;}
  report.stage=native_enrichment_checkpoint_stage::preparation;
  if(policy.response.enabled&&resources&&resources->response_request){
   report.response.requested_roots=resources->response_request->count;
   report.response.owner_revision=resources->owner_revision;
   if(resources->extend&&resources->previous&&resources->response_memory){
    auto response_limits=policy.response;
    if(response_limits.max_work>meter.remaining())response_limits.max_work=meter.remaining();
    const bool captured=response_comparison.prepare(*resources->previous,chart,visible,source,
      *resources->response_request,*resources->response_memory,scratch,response_limits,policy.extension,
      resources->owner_revision,report.response,problem,stop);
    observe();if(!meter.debit(report.response.work))return false;
    if(!captured)return false;
    problem={};
   }
  }
  auto limits=policy.chart;if(!resources&&limits.max_work>meter.remaining())limits.max_work=meter.remaining();
  report.stage=native_enrichment_checkpoint_stage::preparation;
  const auto chart_before=resources?resources->chart_work_before:0;bool chart_ok{};
  {phase_timer timed{report.preparation_ns};
   chart_ok=resources&&resources->extend?chart.extend_source(source,scratch,policy.extension,report.chart,problem,stop,meter.remaining()):
     chart.initialize(source,source,owner,scratch,limits,report.chart,problem,resources?meter.remaining():none);
  }
  if(report.chart.work<chart_before)return fail(problem,errc::invalid_graph,0,"checkpoint chart WORK moved backwards");
  report.current_source_ready=report.chart.initialized&&chart.is_graph_basis_for(source,source);
  report.incremental_accepted=resources&&resources->extend&&report.current_source_ready&&report.chart.extension.adopted;
  if(resources&&resources->extend&&!report.current_source_ready){
   if(report.chart.work<chart_before||!meter.debit(report.chart.work-chart_before))return false;
   report.chart_work_delta=report.chart.work-chart_before;
   if(problem.code!=errc::resource_limit&&problem.code!=errc::unsupported)return false;
   remember(problem);report.route=native_enrichment_checkpoint_route::retained_refused;return true;
  }
  if(chart_ok&&report.chart.initialized){report.stage=native_enrichment_checkpoint_stage::solve;phase_timer timed{report.solve_ns};
   const auto already=report.chart.work-chart_before;
   chart_ok=already<=meter.remaining()?chart.solve(scratch,report.chart,problem,stop,meter.remaining()-already):fail(problem,errc::invalid_graph,0,"retained preparation exceeded call WORK");
  }
  report.chart_work_delta=report.chart.work-chart_before;
  observe();if(!meter.debit(report.chart_work_delta))return false;
  if(report.chart.profile_basis||report.chart.objective!=dag_fitch_chart_objective::reference_ua)
   return fail(problem,errc::invalid_graph,0,"whole Source checkpoint obtained a restricted chart objective");
  if(!chart_ok){
   if(problem.code!=errc::resource_limit&&report.chart.stop!=dag_fitch_chart_stop::cancelled)return false;
   remember(problem);report.cancelled=report.chart.cancelled;
  }
  report.family_value_available=report.chart.witness_available;
  report.family_value_exact=report.chart.completed&&report.chart.optimal&&report.chart.witness_available;
  report.family_lower_bound_available=report.chart.lower_bound_available;
  if(report.chart.completed&&report.chart.optimal&&!report.chart.witness_available)
   return fail(problem,errc::invalid_graph,0,"completed whole Source chart has no coherent witness");
  if(policy.response.enabled&&report.response.attempted&&report.response.baseline_available&&
     report.response.source_bound&&report.response.pattern_bound&&!report.response.capped&&!report.response.cancelled){
   const auto response_work=report.response.work;
   const bool compared=response_comparison.finish(source,chart,scratch,report.response,problem,stop,meter.remaining());
   if(report.response.work<response_work)return fail(problem,errc::invalid_graph,0,"response WORK moved backwards");
   observe();if(!meter.debit(report.response.work-response_work))return false;
   if(!compared)return false;
   problem={};
  }
  if(!report.family_value_exact&&deferred.code==errc::none){
   error cause{};fail(cause,errc::resource_limit,report.chart.work,"whole Source chart stopped before an exact optimum");remember(cause);
  }
  if(report.cancelled||cancelled())return true;
  if(report.chart.initialized){
   if(meter.remaining()){
    report.stage=native_enrichment_checkpoint_stage::frontiers;auto frontier_limits=policy.frontiers;
    if(frontier_limits.max_work>meter.remaining())frontier_limits.max_work=meter.remaining();
    const bool summarized=summarize_native_chart_frontiers(source,chart,frontier_limits,report.frontiers,problem,stop);
    observe();if(!meter.debit(report.frontiers.work))return false;
    report.frontiers_complete=summarized&&report.frontiers.completed;
    if(!summarized){
     if(problem.code!=errc::resource_limit&&report.frontiers.stop!=native_chart_part_stop::cancelled)return false;
     remember(problem);report.cancelled=report.frontiers.cancelled;
    }
   }else {error cause{};fail(cause,errc::resource_limit,report.metered_work,"checkpoint WORK exhausted before frontier observation");remember(cause);}
  }
  if(!report.family_value_exact){
   if(deferred.code==errc::none){error cause{};fail(cause,errc::resource_limit,report.chart.work,"whole Source chart is incomplete, with no optimum certificate");remember(cause);}
   return true;
  }
  if(!requested||report.cancelled||cancelled())return true;
  if(!meter.remaining()){error cause{};fail(cause,errc::resource_limit,report.metered_work,"checkpoint WORK exhausted before whole witness emission");remember(cause,true);return true;}
  graph raw;buffer<uint64_t> raw_source{raw_memory};
  load_options raw_options=*options;raw_options.memory=&raw_memory;raw_options.workers=1;raw_options.root_boundary={};
  raw_options.max_nodes=options->max_nodes<policy.chart.max_nodes?options->max_nodes:policy.chart.max_nodes;
  raw_options.max_edges=options->max_edges<policy.chart.max_edges?options->max_edges:policy.chart.max_edges;
  report.stage=native_enrichment_checkpoint_stage::emission;
  const auto emission_limit=policy.emission_work<meter.remaining()?policy.emission_work:meter.remaining();
  bool emitted{};{phase_timer timed{report.emission_ns};emitted=chart.materialize_source_witness(raw,raw_options,scratch,report.materialization,problem,&raw_source,nullptr,stop,emission_limit);}
  const auto emission_error=problem;error inspection{};
  if(!chart.inspect(report.chart,inspection)){problem=inspection;return false;}problem=emission_error;
  observe();if(!meter.debit(report.materialization.work))return false;
  if(!checked_add(report.chart_work_delta,report.materialization.work,report.chart_work_delta))return fail(problem,errc::overflow,0,"checkpoint chart delta overflows");
  if(!emitted){if(problem.code!=errc::resource_limit&&report.materialization.stop!=dag_fitch_chart_stop::cancelled)return false;remember(problem,true);report.cancelled=report.materialization.stop==dag_fitch_chart_stop::cancelled;return true;}
  if(cancelled(true))return true;
  report.stage=native_enrichment_checkpoint_stage::embedding;
  load_options query_options=raw_options;query_options.memory=&working;query_options.max_nodes=policy.chart.max_nodes;query_options.max_edges=policy.chart.max_edges;
  {
   phase_timer timed{report.embedding_ns};
   tree_sampler embedded;sampling_validation_metrics proof{};
   if(!embedded.initialize(source,query_options,problem)||!embedded.verify(raw,query_options,problem,&proof)){
    observe();if(problem.code!=errc::resource_limit)return false;remember(problem,true);return true;
   }
  }
  observe();if(cancelled(true))return true;
  // Owned whole Source parse replaces chart storage before the full checks.
  if(!resources)chart.reset();observe();
  phase_timer publication_timer{report.publication_ns};
  // Fitch discovery includes original internal records in the emitted parse,
  // including sites constant in all leaves. Bound every distinct discovered
  // coordinate by the raw record count, rather than leaf observation entries.
  uint64_t rows{},cells{},planned{};const auto sites=raw.mutations.size()<source.reference_sequence.size?raw.mutations.size():source.reference_sequence.size;
  const uint64_t passes=policy.assignment.emission==fitch_emission::two_pass?3:2;
  if(!checked_add(raw.nodes.size(),raw.edges.size(),rows)||!checked_mul(rows,sites,cells)||!checked_mul(cells,passes,planned))
   return fail(problem,errc::overflow,0,"whole checkpoint publication plan overflows");
  if(planned>policy.publication_work||planned>meter.remaining()){
   error cause{};fail(cause,errc::resource_limit,planned,"whole checkpoint publication exceeds remaining allowance");remember(cause,true);return true;
  }
  const auto publication_debit=[&](uint64_t nodes,uint64_t edges) noexcept {
   uint64_t paid{};if(!checked_add(nodes,edges,paid))return fail(problem,errc::overflow,0,"checkpoint publication counter overflows");
   if(paid>policy.publication_work-report.publication_work)return fail(problem,errc::invalid_graph,paid,"whole checkpoint publication exceeded phase cap");
   report.publication_work+=paid;return meter.debit(paid);
  };
  {
   tree_fitch fitch;
   if(!fitch.initialize(raw,query_options,problem)){observe();if(problem.code!=errc::resource_limit)return false;remember(problem,true);return true;}
   if(cancelled(true))return true;
   report.stage=native_enrichment_checkpoint_stage::assignment;
   const bool assigned=fitch.reassign(*output,*options,policy.assignment,report.assignment,problem);const auto assignment_error=problem;
   observe();if(!publication_debit(report.assignment.node_site_cells,report.assignment.edge_site_cells))return false;problem=assignment_error;
   if(!assigned){if(problem.code!=errc::resource_limit)return false;remember(problem,true);return true;}
   if(cancelled(true))return true;
   report.stage=native_enrichment_checkpoint_stage::verification;
   const bool verified=fitch.verify(*output,query_options,policy.assignment,problem,&report.verification);const auto verification_error=problem;
   observe();if(!publication_debit(report.verification.node_site_cells,report.verification.edge_site_cells))return false;problem=verification_error;
   if(!verified){if(problem.code!=errc::resource_limit)return false;remember(problem,true);return true;}
  }
  if(!check_native_observations(source,*output,working,problem)){
   observe();if(problem.code!=errc::resource_limit)return false;remember(problem,true);return true;
  }
  uint64_t literal{},ua{};if(!native_tree_records(*output,literal,ua,problem))return false;
  if(report.assignment.score!=report.chart.best_score||report.verification.score!=report.chart.best_score||literal!=report.chart.best_score||
     report.assignment.ua_score!=report.verification.ua_score||ua!=report.verification.ua_score)
   return fail(problem,errc::invalid_graph,literal,"global chart and independently verified whole TOTAL/actual-UA disagree");
  observe();if(cancelled(true))return true;
  publication_timer.finish();
  report.stage=native_enrichment_checkpoint_stage::map;
  if(!meter.remaining()){error cause{};fail(cause,errc::resource_limit,report.metered_work,"checkpoint WORK exhausted before Source map proof");remember(cause,true);return true;}
  const auto map_limit=policy.map_work<meter.remaining()?policy.map_work:meter.remaining();
  {
   phase_timer timed{report.map_ns};buffer<uint64_t> fresh_raw{working},fresh_source{working};
   const bool mapped=compose_native_witness_map(raw,*output,raw_source,working,fresh_raw,fresh_source,map_limit,report.map_work,problem);
   const auto map_error=problem;observe();if(!meter.debit(report.map_work))return false;problem=map_error;
   if(!mapped){if(problem.code!=errc::resource_limit)return false;remember(problem,true);return true;}
  }
  if(cancelled(true))return true;
  report.whole_total=literal;report.actual_ua=ua;
  report.published=true;report.whole_verified=true;report.family_member_verified=true;
  return true;
 }();
 if(!resources)local_chart.reset();
 observe();bool retired=true;
 const memory_budget* private_owners[]{&owner,&scratch,&working,&raw_memory};
 for(const auto* memory:private_owners){
  if(memory->current()&&(!resources||memory!=&owner))retired=false;
  saturating(report.private_peak_bytes,memory->peak(),report.copy_counter_saturated);
  saturating(report.private_copy_bytes,memory->tracked_copy_bytes(),report.copy_counter_saturated);
 }
 if(requested&&report.output.copy_bytes==none)report.copy_counter_saturated=true;
 report.total_ns=clock_ns()-began;
 if(!okay||!retired){
  if(okay)fail(problem,errc::invalid_graph,0,"checkpoint retained a private owner after joined return");
  report.problem=problem;report.status=native_enrichment_checkpoint_status::invalid;report.cost_complete=false;report.censored=true;
  report.family_value_available=false;report.family_value_exact=false;report.family_lower_bound_available=false;
  report.response.available=false;report.response.complete=false;report.response.source_binding=nullptr;
  report.published=false;report.whole_verified=false;report.family_member_verified=false;return false;
 }
 report.problem=deferred;
 report.cost_complete=report.price_complete&&report.family_value_exact&&report.frontiers_complete&&(!requested||report.published)&&
  deferred.code==errc::none&&!report.cancelled;
 report.censored=!report.cost_complete;
 report.status=report.cost_complete?native_enrichment_checkpoint_status::exact:
  (report.current_source_ready?native_enrichment_checkpoint_status::incomplete:native_enrichment_checkpoint_status::refused);
 if(report.cost_complete)report.stage=native_enrichment_checkpoint_stage::complete;
 else if(deferred.code!=errc::none)report.stage=deferred_stage;
 problem={};return true;
}
bool checkpoint_native_enrichment_source(const graph& source,uint64_t generation,graph* output,const load_options* options,
 native_enrichment_checkpoint_policy policy,native_enrichment_checkpoint_report& report,error& problem,ogi::stop_token stop,
 const native_enrichment_response_request* response_request) noexcept {
 const bool okay=native_context_detail::checkpoint_with_resources(source,generation,output,options,policy,report,problem,stop,nullptr);
 if(okay&&policy.response.enabled&&response_request)report.response.requested_roots=response_request->count;
 return okay;
}
} // namespace ogi_phylo
