#include "native_enrichment_feedback_internal.hpp"
#include <ogi_phylo/native_witness.hpp>
#include <ogi/new.hpp>
namespace ogi_phylo {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
bool finite(uint64_t n) noexcept{return n&&n!=none;}
bool add(uint64_t& n,uint64_t more,error& e) noexcept{return checked_add(n,more,n)||fail(e,errc::overflow,0,"retained checkpoint reservation overflows");}
void clear(graph& g) noexcept{g.~graph();::new(&g)graph{};}
bool same_chart(const dag_fitch_chart_limits& a,const dag_fitch_chart_limits& b) noexcept{
 return a.max_work==b.max_work&&a.max_combinations==b.max_combinations&&a.max_states==b.max_states&&a.max_patterns==b.max_patterns&&
  a.max_nodes==b.max_nodes&&a.max_edges==b.max_edges&&a.first_parse_seed==b.first_parse_seed&&a.singleton_reuse==b.singleton_reuse&&
  a.unit_reductions==b.unit_reductions&&a.relaxation==b.relaxation;
}
bool same(const native_enrichment_checkpoint_policy& a,const native_enrichment_checkpoint_policy& b) noexcept{
 const auto& x=a.response;const auto& y=b.response;
 const bool response_same=x.enabled==y.enabled&&x.prime_baseline==y.prime_baseline&&x.max_roots==y.max_roots&&x.max_slots==y.max_slots&&
  x.max_hops==y.max_hops&&x.max_branches==y.max_branches&&x.max_observations==y.max_observations&&x.max_rows==y.max_rows&&
  x.max_patterns==y.max_patterns&&x.max_cells==y.max_cells&&x.max_bytes==y.max_bytes&&x.max_work==y.max_work&&x.exploration_slots==y.exploration_slots;
 return response_same&&same_chart(a.chart,b.chart)&&a.price.max_nodes==b.price.max_nodes&&a.price.max_edges==b.price.max_edges&&a.price.max_work==b.price.max_work&&a.price.multiplicity_cap==b.price.multiplicity_cap&&
  a.frontiers.max_nodes==b.frontiers.max_nodes&&a.frontiers.max_work==b.frontiers.max_work&&
  a.extension.max_nodes==b.extension.max_nodes&&a.extension.max_edges==b.extension.max_edges&&a.extension.max_work==b.extension.max_work&&
  a.assignment.tile_sites==b.assignment.tile_sites&&a.assignment.max_active_sites==b.assignment.max_active_sites&&a.assignment.max_node_site_work==b.assignment.max_node_site_work&&
  a.assignment.genome_access==b.assignment.genome_access&&a.assignment.emission==b.assignment.emission&&
  (a.assignment.emission!=fitch_emission::transition_journal||a.assignment.max_journal_entries==b.assignment.max_journal_entries)&&
  a.emission_work==b.emission_work&&a.map_work==b.map_work&&a.publication_work==b.publication_work&&a.max_work==b.max_work&&
  a.chart_bytes==b.chart_bytes&&a.role_bytes==b.role_bytes&&a.retained_bytes==b.retained_bytes&&a.aggregate_bytes==b.aggregate_bytes&&
  a.source_snapshot_bytes==b.source_snapshot_bytes&&a.max_session_calls==b.max_session_calls&&a.session_max_work==b.session_max_work&&a.fallback==b.fallback;
}
}
struct native_enrichment_checkpoint_session::state {
 memory_budget owner,scratch,working,raw,snapshot0,snapshot1,response;graph source[2];dag_fitch_chart chart;
 int current{-1};uint64_t generation{},revision{},chart_work{},combinations{},states{};
 explicit state(const native_enrichment_checkpoint_policy& p) noexcept:owner{p.chart_bytes},scratch{p.role_bytes},working{p.role_bytes},raw{p.retained_bytes},snapshot0{p.source_snapshot_bytes},snapshot1{p.source_snapshot_bytes},response{p.response.enabled?p.response.max_bytes:0}{}
 memory_budget& snapshot(unsigned n) noexcept{return n?snapshot1:snapshot0;}
};
bool native_enrichment_checkpoint_session_reservation(const native_enrichment_checkpoint_policy& p,uint64_t control,uint64_t output,uint64_t& out,error& e) noexcept{
 if(!finite(control)||!finite(p.source_snapshot_bytes)||!finite(p.max_session_calls)||!finite(p.session_max_work)||
    !finite(p.extension.max_nodes)||!finite(p.extension.max_edges)||!finite(p.extension.max_work)||unsigned(p.fallback)>unsigned(native_enrichment_checkpoint_fallback::cold))
  return fail(e,errc::invalid_graph,0,"retained checkpoint needs finite session/map/snapshot limits");
 uint64_t full{};if(!native_enrichment_checkpoint_reservation(p,1,full,e))return false;--full;
 uint64_t bytes=full;
 if(!add(bytes,p.source_snapshot_bytes,e)||!add(bytes,p.source_snapshot_bytes,e)||!add(bytes,control,e)||!add(bytes,output,e))return false;
 if(p.fallback==native_enrichment_checkpoint_fallback::cold&&!add(bytes,full,e))return false;
 if(bytes>p.aggregate_bytes)return fail(e,errc::resource_limit,bytes,"retained checkpoint session exceeds aggregate reservation");
 out=bytes;e={};return true;
}
native_enrichment_checkpoint_session::~native_enrichment_checkpoint_session(){reset();}
void native_enrichment_checkpoint_session::reset() noexcept{
 if(state_){state_->~state();control_->deallocate(state_);}state_=nullptr;control_=nullptr;policy_=native_enrichment_checkpoint_policy{};last_=native_enrichment_checkpoint_report{};calls_=work_=0;blocked_=false;poisoned_={};
}
bool native_enrichment_checkpoint_session::active() const noexcept{return control_!=nullptr;}
bool native_enrichment_checkpoint_session::owns_provider(const memory_budget* p) const noexcept{
 return p&&(p==control_||(state_&&(p==&state_->owner||p==&state_->scratch||p==&state_->working||p==&state_->raw||p==&state_->snapshot0||p==&state_->snapshot1||p==&state_->response)));
}
bool native_enrichment_checkpoint_session::compatible(const native_enrichment_checkpoint_policy& p) const noexcept{return active()&&same(policy_,p);}
bool native_enrichment_checkpoint_session::initialize(memory_budget& control,native_enrichment_checkpoint_policy p,error& e) noexcept{
 if(active())return (&control==control_&&compatible(p))?(e=error{},true):fail(e,errc::invalid_graph,0,"retained checkpoint captured policy/provider differs");
 if(control.current())return fail(e,errc::invalid_graph,0,"retained checkpoint control provider is not dedicated");
 uint64_t bytes{};if(!native_enrichment_checkpoint_session_reservation(p,control.limit(),0,bytes,e))return false;
 if(control.limit()<sizeof(state)+32)return fail(e,errc::resource_limit,sizeof(state),"retained checkpoint control budget is too small");
 p.chart.cancellation={};p.caller_held_bytes=0;p.caller_held_bytes_known=false;policy_=p;control_=&control;e={};return true;
}
uint64_t native_enrichment_checkpoint_session::reserved_bytes() const noexcept{
 if(!active())return 0;uint64_t n{};error e{};return native_enrichment_checkpoint_session_reservation(policy_,control_->limit(),0,n,e)?n:none;
}
uint64_t native_enrichment_checkpoint_session::owned_bytes() const noexcept{
 if(!active())return 0;uint64_t n=control_->current();error e{};if(state_){const memory_budget* roles[]{&state_->owner,&state_->scratch,&state_->working,&state_->raw,&state_->snapshot0,&state_->snapshot1,&state_->response};for(const auto* p:roles)if(!add(n,p->current(),e))return none;}return n;
}
uint64_t native_enrichment_checkpoint_session::peak_bytes() const noexcept{
 if(!active())return 0;uint64_t n=control_->peak();error e{};if(state_){const memory_budget* roles[]{&state_->owner,&state_->scratch,&state_->working,&state_->raw,&state_->snapshot0,&state_->snapshot1,&state_->response};for(const auto* p:roles)if(!add(n,p->peak(),e))return none;}return n;
}
bool native_enrichment_checkpoint_session::inspect(native_enrichment_checkpoint_session_report& out,error& e) const noexcept{
 if(!active())return fail(e,errc::invalid_graph,0,"retained checkpoint session is not initialized");
 native_enrichment_checkpoint_session_report r{};r.policy=policy_;r.last=last_;r.last.response.source_binding=nullptr;r.active=true;r.calls=calls_;r.lifetime_work=work_;
 r.reserved_bytes=reserved_bytes();r.owned_bytes=owned_bytes();r.peak_bytes=peak_bytes();r.owner_exhausted=blocked_||calls_>=policy_.max_session_calls||work_>=policy_.session_max_work||(state_&&(state_->chart_work>=policy_.chart.max_work||state_->combinations>=policy_.chart.max_combinations));
 if(state_){r.has_source=state_->current>=0;r.generation=state_->generation;if(r.has_source){dag_fitch_chart_metrics m{};error ignored{};
  r.current_source_ready=poisoned_.code==errc::none&&state_->chart.is_graph_basis_for(state_->source[state_->current],state_->source[state_->current])&&state_->chart.inspect(m,ignored)&&m.initialized;
 }}out=r;e={};return true;
}
bool native_enrichment_checkpoint_session::checkpoint(const graph& input,uint64_t generation,graph* output,const load_options* options,
 native_enrichment_checkpoint_policy p,native_enrichment_checkpoint_report& report,error& e,ogi::stop_token stop,
 const native_enrichment_response_request* response_request) noexcept{
 if(!compatible(p))return fail(e,errc::invalid_graph,0,"retained checkpoint policy is not captured/compatible");
 if(poisoned_.code!=errc::none){e=poisoned_;return false;}
 const bool requested=output!=nullptr;const auto token=p.chart.cancellation;
 if(stop.stop_possible()&&token.stop_possible()&&stop!=token)return fail(e,errc::invalid_graph,0,"retained checkpoint cancellation tokens differ");
 if(!stop.stop_possible())stop=token;p.chart.cancellation=stop;
 if(requested!=(options!=nullptr)||owns_provider(input.memory)||
    (requested&&(!options->memory||!finite(options->memory->limit())||owns_provider(options->memory)||options->memory==input.memory||output==&input||options->memory->current()||
     output->memory||output->finalized||output->nodes.size()||output->edges.size()||output->strings.size()||output->mutations.size()||output->alleles.size()||output->samples.size()||output->annotations.size()||output->incoming.size()||output->outgoing.size()||output->topological.size()||
     !finite(options->max_nodes)||!finite(options->max_edges)||!options->workers||options->workers>256||options->root_boundary.storage||options->root_boundary.genome.id||options->root_boundary.genome.count)))
  return fail(e,errc::invalid_graph,0,"retained checkpoint requires fresh distinct ordinary output");
 uint64_t call_reserved{};error reservation_error{};
 const bool admitted=native_enrichment_checkpoint_session_reservation(p,control_->limit(),requested?options->memory->limit():0,call_reserved,reservation_error);
 if(!admitted&&reservation_error.code!=errc::resource_limit){e=reservation_error;return false;}
 const auto began=clock_ns();
 report=native_enrichment_checkpoint_report{};report.generation=generation;report.source_nodes=input.nodes.size();report.source_edges=input.edges.size();report.source_columns=input.reference_sequence.size;
 report.route=native_enrichment_checkpoint_route::retained_refused;report.status=native_enrichment_checkpoint_status::refused;report.censored=true;report.reserved_bytes=call_reserved;
 if(!admitted){report.problem=reservation_error;report.reserved_bytes=reservation_error.offset;report.session_calls=calls_;report.lifetime_work=work_;last_=report;last_.response.source_binding=nullptr;e={};return true;}
 const auto refused=[&](const char* text) noexcept{
  fail(report.problem,errc::resource_limit,work_,text);report.owner_exhausted=true;report.session_calls=calls_;report.lifetime_work=work_;
  if(state_){error ignored{};state_->chart.inspect(report.chart,ignored);report.retained_generation=state_->generation;}
  report.total_ns=clock_ns()-began;last_=report;last_.response.source_binding=nullptr;e={};return true;
 };
 if(blocked_||calls_>=p.max_session_calls||work_>=p.session_max_work||(state_&&(state_->chart_work>=p.chart.max_work||state_->combinations>=p.chart.max_combinations)))return refused("retained checkpoint lifetime is exhausted");
 ++calls_;report.attempted=true;
 if(!state_){auto* memory=control_->allocate(sizeof(state),e);if(!memory){blocked_=true;return refused("retained checkpoint state allocation refused");}state_=::new(memory)state{policy_};}
 auto& s=*state_;const unsigned slot=s.current==0?1u:0u;clear(s.source[slot]);
 p.max_work=p.max_work<p.session_max_work-work_?p.max_work:p.session_max_work-work_;
 const load_options snapshot_options{.memory=&s.snapshot(slot),.max_nodes=p.chart.max_nodes,.max_edges=p.chart.max_edges};
 const auto copied_before=s.snapshot(slot).tracked_copy_bytes();
 if(!clone_native_graph(input,s.source[slot],snapshot_options,e)){
  const auto copied=s.snapshot(slot).tracked_copy_bytes();
  report.snapshot_copy_bytes=copied_before==none||copied==none||copied<copied_before?none:copied-copied_before;
  clear(s.source[slot]);report.private_peak_bytes=peak_bytes();report.private_copy_bytes=control_->tracked_copy_bytes();
  const memory_budget* observed[]{&s.owner,&s.scratch,&s.working,&s.raw,&s.snapshot0,&s.snapshot1,&s.response};
  for(const auto* role:observed)if(report.private_copy_bytes==none||role->tracked_copy_bytes()==none||!checked_add(report.private_copy_bytes,role->tracked_copy_bytes(),report.private_copy_bytes)){report.private_copy_bytes=none;break;}
  report.copy_counter_saturated=report.snapshot_copy_bytes==none||report.private_copy_bytes==none;report.problem=e;report.stage=native_enrichment_checkpoint_stage::preparation;
  report.session_calls=calls_;report.lifetime_work=work_;report.owner_exhausted=blocked_||calls_>=p.max_session_calls||work_>=p.session_max_work||s.chart_work>=p.chart.max_work||s.combinations>=p.chart.max_combinations;
  report.total_ns=clock_ns()-began;last_=report;last_.response.source_binding=nullptr;
  if(e.code!=errc::resource_limit){report.status=native_enrichment_checkpoint_status::invalid;last_=report;last_.response.source_binding=nullptr;return false;}
  e={};return true;
 }
 const auto copied_after=s.snapshot(slot).tracked_copy_bytes();
 const auto snapshot_copies=copied_before==none||copied_after==none||copied_after<copied_before?none:copied_after-copied_before;
 dag_fitch_chart_metrics before{};error ignored{};const bool extend=s.current>=0;
 if(extend&&!s.chart.inspect(before,e))return false;
 native_context_detail::checkpoint_resources resources{s.owner,s.scratch,s.working,s.raw,s.chart,&input,{&s.snapshot0,&s.snapshot1,control_},extend,before.work,extend?&s.source[s.current]:nullptr,&s.response,response_request,s.revision+1};
 bool okay=native_context_detail::checkpoint_with_resources(s.source[slot],generation,output,options,p,report,e,stop,&resources);
 const bool rebound=s.chart.is_graph_basis_for(s.source[slot],s.source[slot]);
 struct adopted_failure {
  bool adopted;error& cause;error& poison;bool accepted{};
  ~adopted_failure(){if(adopted&&!accepted){poison=cause;if(poison.code==errc::none)fail(poison,errc::invalid_graph,0,"retained checkpoint failed after Source adoption");}}
 } adoption{rebound,e,poisoned_};
 dag_fitch_chart_metrics after{};const bool chart_present=s.chart.inspect(after,ignored);
 if(chart_present&&(after.work<before.work||after.combinations<before.combinations||after.states<before.states))return fail(e,errc::invalid_graph,0,"retained chart lifetime counters decreased");
 if(chart_present){if(!add(s.chart_work,after.work-before.work,e)||!add(s.combinations,after.combinations-before.combinations,e)||!add(s.states,after.states-before.states,e))return false;}
 if(rebound){const int old=s.current;s.current=int(slot);s.generation=generation;++s.revision;if(old>=0&&old!=int(slot))clear(s.source[old]);}
 if(!okay){blocked_=chart_present&&after.phase==dag_fitch_chart_phase::stopped;report.current_source_ready=false;report.family_value_available=report.family_value_exact=report.family_lower_bound_available=false;
  report.response.available=false;report.response.complete=false;report.response.source_binding=nullptr;}
 report.snapshot_copy_bytes=snapshot_copies;report.retained_generation=s.generation;
 report.reused_frontiers=extend&&report.incremental_accepted&&report.chart.extension.reused_nodes;
 report.repair_ready=report.current_source_ready&&report.chart.completed&&!report.chart.extension.pending;
 if(report.incremental_accepted&&!report.chart.extension.affected_nodes&&!report.chart.extension.folded_nodes&&before.nodes==report.chart.nodes&&before.edges==report.chart.edges)report.route=native_enrichment_checkpoint_route::retained_unchanged;
 if(okay&&!rebound&&extend&&report.problem.code==errc::unsupported&&!report.cancelled&&!stop.stop_requested()&&p.fallback==native_enrichment_checkpoint_fallback::cold){
  const auto prefix=report.metered_work,chart_prefix=report.chart_work_delta;
  if(s.chart_work<p.chart.max_work&&s.combinations<p.chart.max_combinations&&s.states<p.chart.max_states&&prefix<p.max_work){
   auto cold=p;if(cold.caller_held_bytes_known&&!add(cold.caller_held_bytes,owned_bytes(),e))return false;
   cold.max_work=p.max_work-prefix;cold.chart.max_work=p.chart.max_work-s.chart_work;
   cold.chart.max_combinations=p.chart.max_combinations-s.combinations;cold.chart.max_states=p.chart.max_states-s.states;
   native_enrichment_checkpoint_report fresh{};error cold_error{};
   okay=checkpoint_native_enrichment_source(input,generation,output,options,cold,fresh,cold_error,stop);
   if(!add(s.chart_work,fresh.chart_work_delta,e)||!add(s.combinations,fresh.chart.combinations,e)||!add(s.states,fresh.chart.states,e))return false;
   report=fresh;report.route=native_enrichment_checkpoint_route::cold_fallback;report.cold_fallback_used=true;report.fallback_prefix_work=prefix;
   if(!add(report.metered_work,prefix,e)||!add(report.chart_work_delta,chart_prefix,e))return false;
   e=cold_error;blocked_=true;
  }
 }
 if(!rebound)clear(s.source[slot]);
 if(report.metered_work>p.max_work||!add(work_,report.metered_work,e))return e.code!=errc::none?false:fail(e,errc::invalid_graph,0,"retained checkpoint exceeded call WORK");
 if(chart_present&&after.phase==dag_fitch_chart_phase::stopped)blocked_=true;
 report.owner_exhausted=blocked_||calls_>=p.max_session_calls||work_>=p.session_max_work||s.chart_work>=p.chart.max_work||s.combinations>=p.chart.max_combinations;
 report.snapshot_copy_bytes=snapshot_copies;report.retained_generation=s.generation;
 report.session_calls=calls_;report.lifetime_work=work_;report.reserved_bytes=call_reserved;report.total_ns=clock_ns()-began;
 if(report.cold_fallback_used){if(!add(report.private_peak_bytes,peak_bytes(),e))report.private_peak_bytes=none;}else report.private_peak_bytes=peak_bytes();
 uint64_t copied=control_->tracked_copy_bytes();const memory_budget* roles[]{&s.owner,&s.scratch,&s.working,&s.raw,&s.snapshot0,&s.snapshot1,&s.response};
 for(const auto* role:roles)if(copied==none||role->tracked_copy_bytes()==none||!checked_add(copied,role->tracked_copy_bytes(),copied)){copied=none;break;}
 if(report.cold_fallback_used){if(copied==none||report.private_copy_bytes==none||!checked_add(copied,report.private_copy_bytes,copied))copied=none;}
 report.private_copy_bytes=copied;report.copy_counter_saturated=report.copy_counter_saturated||copied==none;
 last_=report;last_.response.source_binding=nullptr;adoption.accepted=okay;if(okay)e={};return okay;
}
} // namespace ogi_phylo
