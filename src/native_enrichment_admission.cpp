#include <ogi_phylo/native_enrichment_admission.hpp>
#include <ogi_phylo/native_witness.hpp>
#include "native_enrichment_retained.hpp"
#include <ogi/new.hpp>
namespace ogi_phylo {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
bool finite(uint64_t n) noexcept {return n&&n!=none;}
void clear_graph(graph& g) noexcept {g.~graph();::new(&g) graph{};}
bool empty(const graph& g) noexcept {return !g.memory&&!g.finalized&&!g.nodes.size()&&!g.edges.size()&&!g.mutations.size()&&!g.alleles.size()&&!g.strings.size()&&!g.samples.size()&&!g.annotations.size()&&!g.outgoing.size()&&!g.incoming.size()&&!g.topological.size();}
bool add(uint64_t& n,uint64_t more,error& err) noexcept {
  uint64_t out{};if(!checked_add(n,more,out))return fail(err,errc::overflow,0,"admitted enrichment accounting overflows");n=out;return true;
}
bool work_bound(const native_enrichment_admission_policy& p,uint64_t& out,error& err) noexcept {
  if(!p.round.eager_reference)return native_context_detail::retained_round_work_bound(p.round,out,err);
  const auto& r=p.round;uint64_t total{},local{},scaled{};
  if(!add(total,r.initial_chart.max_work,err)||!add(total,r.final_chart.max_work,err)||
     !add(total,r.tension.max_work,err)||!add(total,r.tension.max_work,err)||
     !add(total,r.targets.max_work,err)||!add(total,r.targets.max_work,err)||
     !add(total,r.map_work,err)||!add(total,r.map_work,err)||
     !add(local,r.context.max_work,err)||!add(local,r.context.max_publication_work,err))return false;
  if(r.context.outcomes.max_count>1&&(!add(local,r.context.outcomes.max_work,err)||!add(local,r.context.outcomes.max_publication_work,err)))return false;
  if(!checked_mul(local,r.targets.max_targets,scaled))return fail(err,errc::overflow,0,"admitted enrichment captured WORK bound overflows");
  if(!add(total,scaled,err))return false;out=total;return true;
}
bool actual_work(const native_enrichment_round_report& r,uint64_t& out,error& err) noexcept {
  if(r.retained_path)return native_context_detail::retained_round_actual_work(r,out,err);
  uint64_t n{};
  if(!add(n,r.initial_chart.work,err)||!add(n,r.final_chart.work,err)||
     !add(n,r.initial_tension.work,err)||!add(n,r.next_tension.work,err)||
     !add(n,r.initial_plan.work,err)||!add(n,r.next_plan.work,err)||!add(n,r.map_work,err))return false;
  if(r.attempted_targets>native_enrichment_max_targets)return fail(err,errc::invalid_graph,0,"admitted enrichment target report extent differs");
  for(uint64_t i=0;i<r.attempted_targets;++i){const auto& s=r.targets[i].search;
    if(!add(n,s.work,err)||!add(n,s.publication_work,err)||!add(n,s.outcomes.work,err)||!add(n,s.outcomes.publication_work,err))return false;
  }
  out=n;return true;
}
bool payload_bytes(const graph& g,uint64_t& out,error& err) noexcept {
  uint64_t n{};
  const auto table=[&](uint64_t count,uint64_t width) noexcept {uint64_t bytes{};
    if(!checked_mul(count,width,bytes))return fail(err,errc::overflow,0,"admitted enrichment table payload overflows");return add(n,bytes,err);};
  if(!table(g.nodes.size(),sizeof(node))||!table(g.edges.size(),sizeof(edge))||!table(g.mutations.size(),sizeof(mutation))||
     !table(g.alleles.size(),sizeof(int32_t))||!table(g.strings.size(),sizeof(uint8_t))||!table(g.samples.size(),sizeof(text_ref))||
     !table(g.annotations.size(),sizeof(text_ref))||!table(g.outgoing.size(),sizeof(uint64_t))||
     !table(g.incoming.size(),sizeof(uint64_t))||!table(g.topological.size(),sizeof(uint64_t)))return false;
  out=n;return true;
}
uint64_t next_seed(uint64_t seed,uint64_t ordinal) noexcept {
  if(!ordinal)return seed;uint64_t x=seed+ordinal*0x9e3779b97f4a7c15ULL;
  x=(x^(x>>30))*0xbf58476d1ce4e5b9ULL;x=(x^(x>>27))*0x94d049bb133111ebULL;return x^(x>>31);
}
struct elapsed {native_enrichment_admission_report& report;uint64_t start{clock_ns()};~elapsed(){report.total_ns=clock_ns()-start;}};
struct response_loans {
  native_enrichment_admission_report& report;
  ~response_loans(){
    report.feedback_baseline.response.source_binding=nullptr;report.last_checkpoint.response.source_binding=nullptr;
    report.last_feedback.preferences.source=nullptr;
    for(uint64_t i=0;i<native_enrichment_max_rounds;++i){
      report.trials[i].feedback.response.source_binding=nullptr;
      report.trials[i].feedback_decision.preferences.source=nullptr;
    }
  }
};
bool record_parent_targets(const native_enrichment_round_report& round,native_enrichment_admission_trial& trial,error& err) noexcept {
  const auto& selection=round.selection;
  if(selection.ranking.parent_requested>native_chart_part_parent_capacity||selection.count>native_chart_part_capacity)
    return fail(err,errc::invalid_graph,0,"parent-context selection report extent differs");
  trial.parent_requested=selection.ranking.parent_requested;
  for(uint64_t i=0;i<trial.parent_requested;++i)trial.parent_requests[i]=selection.ranking.parent[i];
  trial.parent_selection_complete=round.retained_path&&selection.completed;if(!trial.parent_selection_complete)return true;
  for(uint64_t i=0;i<selection.count;++i){const auto& choice=selection.selected[i];
    if(choice.structural.kind!=native_chart_part_kind::parent_context)continue;
    auto& target=trial.parent_targets[trial.parent_target_count++];
    target.selection_index=i;target.source_root=choice.source_root;target.original_w_carrier=choice.original_w_carrier;
    target.trigger_child=choice.structural.trigger_child;target.trigger_clade=choice.structural.trigger_clade;
    target.trigger_slot=choice.structural.trigger_slot;target.focused=choice.origin==native_context_selection_origin::parent_context;
    const auto bit=uint64_t{1}<<i;trial.parent_selected_root_bits|=bit;if(target.focused)trial.parent_focused_root_bits|=bit;
    const auto& region=round.retained_enrichment.preparation.regions[i];const auto& search=region.enrichment;
    target.region_attempted=region.attempted;
    if(!region.attempted||region.source_root!=choice.source_root||region.witness_carrier!=choice.original_w_carrier)continue;
    target.search_attempted=search.attempted;target.search_prepared=search.prepared;target.search_completed=search.attempted&&search.completed;
    target.starts=search.started;target.trials=search.trials;target.search_started=search.prepared&&search.started;
    if(search.attempted)trial.parent_searched_root_bits|=bit;
    if(target.search_completed)trial.parent_completed_root_bits|=bit;
  }
  return true;
}
} // namespace
bool native_enrichment_admission_reservation(const native_enrichment_admission_policy& requested,
    uint64_t family_output_limit,uint64_t best_output_limit,uint64_t& bytes,uint64_t& bound,error& err,const native_enrichment_checkpoint_session* retained_session) noexcept {
  err={};auto p=requested;
  if(!prepare_native_enrichment_round_policy(requested.round,true,p.round,err))return false;
  if(&bytes==&bound||!p.max_rounds||p.max_rounds>native_enrichment_max_rounds||p.max_neutral_rounds>p.max_rounds||
     p.max_added_nodes==none||p.max_added_edges==none||!finite(p.max_family_payload_bytes)||!finite(p.max_total_metered_work)||
     !finite(p.candidate_family_bytes)||!finite(p.candidate_best_bytes)||!finite(p.aggregate_bytes)||
     !finite(family_output_limit)||!finite(best_output_limit))return fail(err,errc::invalid_graph,0,"admitted enrichment requires finite bounded policy");
  if(!validate_native_enrichment_feedback_policy(p.feedback,err)||(p.feedback.mode!=native_enrichment_feedback_mode::off&&unsigned(p.feedback.update)>unsigned(native_enrichment_feedback_update::cold)))return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"invalid feedback update mode");
  const uint64_t held_session=retained_session?retained_session->reserved_bytes():0;
  const bool reuse=retained_session&&retained_session->active()&&p.feedback.update==native_enrichment_feedback_update::incremental&&p.feedback.mode!=native_enrichment_feedback_mode::off&&p.feedback.max_checkpoints&&p.feedback.max_total_work;
  if(reuse&&!retained_session->compatible(p.feedback.checkpoint))return fail(err,errc::invalid_graph,0,"admission checkpoint session policy differs");
  uint64_t total{},work{};
  if(!native_enrichment_round_reservation(p.round,p.candidate_family_bytes,p.candidate_best_bytes,total,err,true)||!work_bound(p,work,err)||
     !add(total,p.candidate_family_bytes,err)||!add(total,p.candidate_best_bytes,err)||
     !add(total,family_output_limit,err)||!add(total,best_output_limit,err))return false;
  if(p.round.eager_reference&&(!add(total,p.round.role_bytes,err)||!add(total,p.round.role_bytes,err)))return false;
  if(p.feedback.mode!=native_enrichment_feedback_mode::off&&p.feedback.max_checkpoints&&p.feedback.max_total_work){
    if(reuse){if(!add(total,p.candidate_best_bytes,err)||!add(total,p.candidate_best_bytes,err))return false;}else{
    uint64_t probe{},phase{},session{};
    if(!native_enrichment_checkpoint_reservation(p.feedback.checkpoint,p.candidate_best_bytes,probe,err))return false;
    phase=probe-p.candidate_best_bytes;
    for(unsigned i=0;i<2;++i)if(!add(phase,p.candidate_family_bytes,err)||!add(phase,p.candidate_best_bytes,err)||!add(phase,p.candidate_best_bytes,err))return false;
    if(p.round.eager_reference){if(!checked_mul(p.round.role_bytes,2,session))return fail(err,errc::overflow,0,"feedback initial keeper reservation overflows");}
    else if(!checked_add(p.round.retained_joint.retained_bytes,p.round.retained_enrichment.portfolio.shared_bytes,session)||!add(session,p.round.role_bytes,err))
      return err.code!=errc::none?false:fail(err,errc::overflow,0,"feedback session reservation overflows");
    if(!add(phase,session,err)||!add(phase,family_output_limit,err)||!add(phase,best_output_limit,err)||
       !add(total,p.candidate_best_bytes,err)||!add(total,p.candidate_best_bytes,err))return false;
    if(phase>total)total=phase;
    }
  }
  uint64_t aggregate=total;if(!add(aggregate,held_session,err))return false;
  if(aggregate>p.aggregate_bytes)return fail(err,errc::resource_limit,0,"admitted enrichment roles exceed aggregate reservation");
  bytes=total;bound=work;return true;
}
bool run_admitted_native_enrichment(const graph& source,const graph& incumbent,
    graph& family,const load_options& family_options,graph& best,const load_options& best_options,
    native_enrichment_admission_policy policy,native_enrichment_admission_report& report,error& err,ogi::stop_token stop,native_enrichment_checkpoint_session* retained_session) noexcept {
  err={};uint64_t reserved{},bound{};
  if((retained_session&&(retained_session->owns_provider(source.memory)||retained_session->owns_provider(incumbent.memory)||retained_session->owns_provider(family_options.memory)||retained_session->owns_provider(best_options.memory)))||
     &source==&family||&source==&best||&incumbent==&family||&incumbent==&best||&family==&best||!empty(family)||!empty(best)||
     !family_options.memory||!best_options.memory||family_options.memory==best_options.memory||
     family_options.memory==source.memory||family_options.memory==incumbent.memory||
     best_options.memory==source.memory||best_options.memory==incumbent.memory||!source.memory||!incumbent.memory||
     !source.finalized||!incumbent.finalized||source.root>=source.nodes.size()||
     source.nodes[source.root].genome.id||source.nodes[source.root].genome.count||
     family_options.root_boundary.storage||family_options.root_boundary.genome.id||family_options.root_boundary.genome.count||
     best_options.root_boundary.storage||best_options.root_boundary.genome.id||best_options.root_boundary.genome.count)
    return fail(err,errc::invalid_graph,0,"admitted enrichment requires fresh distinct ordinary graph ownership");
  if(!prepare_native_enrichment_round_policy(policy.round,true,policy.round,err))return false;
  if(!native_enrichment_admission_reservation(policy,family_options.memory->limit(),best_options.memory->limit(),reserved,bound,err,retained_session))return false;
  const bool retained=!policy.round.eager_reference;
  const bool use_retained=retained_session&&retained_session->active()&&policy.feedback.update==native_enrichment_feedback_update::incremental&&policy.feedback.mode!=native_enrichment_feedback_mode::off&&policy.feedback.max_checkpoints&&policy.feedback.max_total_work;
  const auto a=retained?policy.round.retained_enrichment.portfolio.region.chart.cancellation:policy.round.initial_chart.cancellation;
  const auto b=retained?policy.round.retained_joint.chart.cancellation:policy.round.final_chart.cancellation;
  if((stop.stop_possible()&&a.stop_possible()&&stop!=a)||(stop.stop_possible()&&b.stop_possible()&&stop!=b)||
     (a.stop_possible()&&b.stop_possible()&&a!=b))return fail(err,errc::invalid_graph,0,"admitted enrichment cancellation tokens differ");
  if(!stop.stop_possible())stop=a.stop_possible()?a:b;
  if(policy.feedback.mode!=native_enrichment_feedback_mode::off&&policy.feedback.max_checkpoints&&policy.feedback.max_total_work){
    const auto c=policy.feedback.checkpoint.chart.cancellation;
    if(stop.stop_possible()&&c.stop_possible()&&stop!=c)return fail(err,errc::invalid_graph,0,"feedback and admission cancellation tokens differ");
    if(!stop.stop_possible())stop=c;policy.feedback.checkpoint.chart.cancellation=stop;
  }
  if(retained){policy.round.retained_enrichment.portfolio.region.chart.cancellation=stop;policy.round.retained_joint.chart.cancellation=stop;}
  else{policy.round.initial_chart.cancellation=stop;policy.round.final_chart.cancellation=stop;}
  report=native_enrichment_admission_report{};report.attempted=true;report.reserved_bytes=reserved;report.work_bound_per_round=bound;
  response_loans retire_response_loans{report};
  report.source_nodes=source.nodes.size();report.source_edges=source.edges.size();elapsed timer{report};
  report.retained_checkpoint_session=use_retained;
  if(retained_session){report.retained_session_reserved_bytes=retained_session->reserved_bytes();report.retained_session_owned_bytes=retained_session->owned_bytes();report.retained_session_peak_bytes=retained_session->peak_bytes();}
  memory_budget initial_memory{retained?policy.round.retained_joint.retained_bytes:policy.round.role_bytes},query{policy.round.role_bytes};
  memory_budget initial_observations{retained?policy.round.retained_enrichment.portfolio.shared_bytes:policy.round.role_bytes};
  memory_budget f0{policy.candidate_family_bytes},f1{policy.candidate_family_bytes};
  memory_budget b0{policy.candidate_best_bytes},b1{policy.candidate_best_bytes};
  memory_budget p0{policy.candidate_best_bytes},p1{policy.candidate_best_bytes};
  graph initial,families[2],bests[2],probes[2];memory_budget* fm[]{&f0,&f1};memory_budget* bm[]{&b0,&b1};memory_budget* pm[]{&p0,&p1};
  const auto options=[&](memory_budget& memory) noexcept {auto out=family_options;out.memory=&memory;out.workers=1;out.root_boundary={};return out;};
  const auto charge_held=[&](native_enrichment_checkpoint_policy& checkpoint_policy,const graph& inspected) noexcept {
    const memory_budget* held[]{source.memory,incumbent.memory,&initial_memory,&initial_observations,&query,&f0,&f1,&b0,&b1,&p0,&p1,family_options.memory,best_options.memory};
    uint64_t held_bytes=checkpoint_policy.caller_held_bytes;
    for(size_t h=0;h<sizeof(held)/sizeof(*held);++h){
      if(!held[h]||held[h]==inspected.memory)continue;bool duplicate{};
      for(size_t before=0;before<h;++before)if(held[before]==held[h])duplicate=true;
      if(!duplicate&&!add(held_bytes,held[h]->current(),err))return false;
    }
    checkpoint_policy.caller_held_bytes=held_bytes;return true;
  };
  native_context_detail::checked_context_session initial_session;
  fitch_metrics assigned{};uint64_t record_total{},record_ua{};
  const graph* initial_best=&initial;
  if(retained){
    auto limits=policy.round.retained_enrichment.portfolio.witness;
    if(limits.max_work>policy.round.retained_check_work)limits.max_work=policy.round.retained_check_work;
    if(!initial_session.initialize_baseline(incumbent,options(initial_memory),options(query),policy.round.assignment,
         initial_observations,limits,err,stop)||!initial_session.bind_source(source,query,err,stop))return false;
    const auto& receipt=initial_session.receipt();assigned=receipt.assignment;
    report.best_verification=receipt.verification;initial_best=initial_session.canonical();
  }else{
    tree_fitch assigner;
    if(!check_native_observations(source,incumbent,query,err)||!assigner.initialize(incumbent,options(query),err)||
       !assigner.reassign(initial,options(initial_memory),policy.round.assignment,assigned,err)||
       !assigner.verify(initial,options(query),policy.round.assignment,err,&report.best_verification)||
       !check_native_observations(source,initial,query,err))return false;
  }
  report.initial_assignment=assigned;report.initial_verification=report.best_verification;report.initial_fresh_checks=1;
  if(!native_tree_records(*initial_best,record_total,record_ua,err))return false;
  if(assigned.score!=report.best_verification.score||assigned.ua_score!=report.best_verification.ua_score||
     record_total!=assigned.score||record_ua!=assigned.ua_score)
    return fail(err,errc::invalid_graph,0,"admitted enrichment initial whole assignment differs from verification");
  report.initial_best=assigned.score;report.best_total=assigned.score;report.best_ua=assigned.ua_score;
  const graph* current=&source;const graph* chosen=initial_best;int current_slot=-1;
  const auto finish=[&](native_enrichment_admission_stop why,bool complete,const error& cause=error{}) noexcept {
    report.stop=why;report.completed=complete;report.deferred_error=cause;report.cancelled=why==native_enrichment_admission_stop::cancelled;
  };
  auto proposal_policy=policy.round;bool feedback_budget_closed{};uint64_t last_checkpoint_best{};
  if(retained&&use_retained&&policy.feedback.checkpoint.response.enabled&&policy.feedback.checkpoint.response.prime_baseline&&
     report.feedback_attempts<policy.feedback.max_checkpoints&&bound<=policy.max_total_metered_work-report.metered_work){
    native_enrichment_checkpoint_session_report observed{};
    if(!retained_session->inspect(observed,err))return false;
    const bool ready=observed.has_source&&observed.current_source_ready&&observed.last.chart.completed&&observed.last.chart.optimal;
    if(!ready){
      auto checkpoint_policy=policy.feedback.checkpoint;auto& baseline=report.feedback_baseline;
      if(checkpoint_policy.max_work>policy.feedback.max_total_work-report.feedback_metered_work||
         checkpoint_policy.max_work>policy.max_total_metered_work-report.metered_work-bound){
        feedback_budget_closed=true;++report.feedback_budget_refusals;
        baseline.status=native_enrichment_checkpoint_status::refused;baseline.censored=true;
        baseline.source_nodes=current->nodes.size();baseline.source_edges=current->edges.size();baseline.source_columns=current->reference_sequence.size;
        fail(baseline.problem,errc::resource_limit,0,"response baseline cannot reserve checkpoint and first-round WORK");
      }else{
        if(!charge_held(checkpoint_policy,*current))return false;
        report.feedback_baseline_attempted=true;++report.feedback_attempts;error cause{};
        const bool checked=retained_session->checkpoint(*current,0,nullptr,nullptr,checkpoint_policy,baseline,cause,stop);
        if(baseline.metered_work>checkpoint_policy.max_work||!add(report.feedback_metered_work,baseline.metered_work,err)||
           !add(report.metered_work,baseline.metered_work,err))
          return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"response baseline exceeded captured WORK");
        if(!checked){err=cause;return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"response baseline failed without a cause");}
      }
    }
  }
  for(uint64_t ordinal=0;ordinal<policy.max_rounds;++ordinal){
    if(stop.stop_requested()){error cause{};fail(cause,errc::resource_limit,0,"admitted enrichment cancelled at joined boundary");finish(native_enrichment_admission_stop::cancelled,false,cause);break;}
    if(bound>policy.max_total_metered_work-report.metered_work){finish(native_enrichment_admission_stop::work_limit,true);break;}
    const unsigned slot=current_slot==0?1u:0u;clear_graph(families[slot]);clear_graph(bests[slot]);
    auto& trial=report.trials[ordinal];trial.ordinal=ordinal;trial.seed=proposal_policy.context.seed;trial.candidate_generation=ordinal+1;
    trial.before_best=report.best_total;trial.source_nodes=current->nodes.size();trial.source_edges=current->edges.size();
    trial.reserved_work=bound;trial.attempted=true;++report.rounds_attempted;report.retained_next_steering_ready=false;
    auto round_policy=proposal_policy;round_policy.context.seed=trial.seed;error problem{};
    report.last_round=native_enrichment_round_report{};
    if(!prepare_native_enrichment_round_policy(round_policy,true,round_policy,err))return false;
    trial.effective_selected=retained?round_policy.selection.max_selected:round_policy.targets.max_targets;
    trial.effective_explore_first=retained&&round_policy.selection.explore_first;
    trial.effective_outcomes=round_policy.context.outcomes.max_count;
    const bool okay=retained&&ordinal==0?
      native_context_detail::run_retained_enrichment_round(*current,*initial_session.original(),families[slot],options(*fm[slot]),
        bests[slot],options(*bm[slot]),round_policy,report.last_round,problem,stop,&initial_session):
      run_native_enrichment_round(*current,chosen,families[slot],options(*fm[slot]),bests[slot],options(*bm[slot]),
        round_policy,report.last_round,problem,stop);
    const auto& round=report.last_round;uint64_t actual{};
    if(!record_parent_targets(round,trial,err))return false;
    if(!actual_work(round,actual,err)||actual>bound||actual>policy.max_total_metered_work-report.metered_work){
      if(err.code==errc::none)fail(err,errc::invalid_graph,0,"admitted enrichment actual WORK exceeds captured bound");return false;
    }
    trial.metered_work=actual;report.metered_work+=actual;trial.problem=okay?round.deferred_error:problem;
    trial.checkpoint_available=round.checkpoint_available;trial.union_complete=round.union_complete;trial.round_complete=round.round_complete;
    if(!okay){
      if(retained&&problem.code!=errc::resource_limit){
        err=problem;return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"retained core failed without a cause");
      }
      finish(stop.stop_requested()?native_enrichment_admission_stop::cancelled:native_enrichment_admission_stop::failed,false,problem);
      trial.stop=report.stop;break;
    }
    if(!round.checkpoint_available||!round.family_available||round.best_total>report.best_total)
      return fail(err,errc::invalid_graph,0,"admitted enrichment round lost carried whole checkpoint");
    trial.candidate_best=trial.proposal_best=round.best_total;trial.actual_ua=trial.proposal_actual_ua=round.best_ua;
    trial.proposal_gain=trial.before_best-trial.proposal_best;
    trial.candidate_nodes=families[slot].nodes.size();trial.candidate_edges=families[slot].edges.size();
    if(!payload_bytes(families[slot],trial.candidate_payload_bytes,err))return false;
    const bool eligible=round.union_complete&&!round.source_family_fallback;
    const graph* trial_best=&bests[slot];auto trial_verification=round.best_verification;
    auto next_proposal=policy.round;next_proposal.context.seed=next_seed(policy.round.context.seed,ordinal+1);
    // Preferences are exact graph loans. The captured input loan cannot be
    // transferred to a newly published Source without a current observation.
    next_proposal.selection.preferences={};
    if(policy.feedback.mode!=native_enrichment_feedback_mode::off&&policy.feedback.max_total_work&&eligible&&!feedback_budget_closed&&
       report.feedback_attempts<policy.feedback.max_checkpoints&&ordinal%policy.feedback.every_rounds==0){
      trial.feedback_scheduled=true;auto& checkpoint=trial.feedback;const auto& previous=report.last_checkpoint;
      // Conservative scheduling heuristic, NEVER proof of unchanged grammar.
      const bool uninformative=previous.censored&&previous.source_nodes==trial.candidate_nodes&&
        previous.source_edges==trial.candidate_edges&&last_checkpoint_best==trial.candidate_best;
      if(uninformative){trial.feedback_uninformative_skipped=true;++report.feedback_uninformative_skips;}
      else{
        auto checkpoint_policy=policy.feedback.checkpoint;
        if(checkpoint_policy.max_work>policy.feedback.max_total_work-report.feedback_metered_work||
           checkpoint_policy.max_work>policy.max_total_metered_work-report.metered_work){
          trial.feedback_budget_refused=feedback_budget_closed=true;++report.feedback_budget_refusals;
          checkpoint.status=native_enrichment_checkpoint_status::refused;checkpoint.censored=true;
          checkpoint.generation=trial.candidate_generation;checkpoint.source_nodes=trial.candidate_nodes;checkpoint.source_edges=trial.candidate_edges;
          checkpoint.source_columns=families[slot].reference_sequence.size;
          fail(checkpoint.problem,errc::resource_limit,0,"global feedback cumulative WORK cannot admit checkpoint");
        }else{
          const unsigned ps=chosen==&probes[0]?1u:0u;clear_graph(probes[ps]);
          if(!charge_held(checkpoint_policy,families[slot]))return false;
          uint64_t response_roots[native_enrichment_response_root_capacity]{};
          native_enrichment_response_request response_request{};
          const bool request_response=checkpoint_policy.response.enabled&&retained&&round.selection.completed&&round.selection.count;
          if(request_response){
            if(round.selection.count>native_enrichment_response_root_capacity)
              return fail(err,errc::invalid_graph,round.selection.count,"response request exceeds selected-root capacity");
            for(uint64_t i=0;i<round.selection.count;++i)response_roots[i]=round.selection.selected[i].source_root;
            response_request.source=current;response_request.roots=response_roots;response_request.count=round.selection.count;
          }
          trial.feedback_attempted=true;++report.feedback_attempts;
          error checkpoint_error{};const auto output_options=options(*pm[ps]);
          const bool checked=use_retained?retained_session->checkpoint(families[slot],trial.candidate_generation,&probes[ps],&output_options,
            checkpoint_policy,checkpoint,checkpoint_error,stop,request_response?&response_request:nullptr):
            checkpoint_native_enrichment_source(families[slot],trial.candidate_generation,&probes[ps],&output_options,
            checkpoint_policy,checkpoint,checkpoint_error,stop,request_response?&response_request:nullptr);
          if(checkpoint.metered_work>checkpoint_policy.max_work||!add(report.feedback_metered_work,checkpoint.metered_work,err)||
             !add(report.metered_work,checkpoint.metered_work,err))return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"global feedback exceeded captured WORK");
          if(!checked){err=checkpoint_error;return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"global checkpoint failed without a cause");}
          if(checkpoint.family_value_exact&&checkpoint.chart.best_score>round.best_total)
            return fail(err,errc::invalid_graph,0,"whole candidate exact minimum exceeds its explicitly added checked witness");
          trial.feedback_exact_nonwinner=checkpoint.family_value_exact&&checkpoint.chart.best_score==trial.proposal_best;
          if(checkpoint.published){
            if(!checkpoint.whole_verified||!checkpoint.family_member_verified||!probes[ps].finalized)
              return fail(err,errc::invalid_graph,0,"global checkpoint published without whole/member verification");
            if(checkpoint.family_value_exact&&checkpoint.whole_total<=trial.proposal_best){
              trial.feedback_chart_gain_available=true;trial.additional_chart_gain=trial.proposal_best-checkpoint.whole_total;
            }
            if(checkpoint.whole_total<trial.candidate_best){trial.feedback_witness_selected=true;trial_best=&probes[ps];trial.candidate_best=checkpoint.whole_total;
              trial.actual_ua=checkpoint.actual_ua;trial_verification=checkpoint.verification;}
          }
        }
        report.last_checkpoint=checkpoint;last_checkpoint_best=trial.candidate_best;
        native_enrichment_feedback_input input{};input.candidate_source=&families[slot];input.candidate_generation=trial.candidate_generation;
        input.source_nodes=trial.source_nodes;input.source_edges=trial.source_edges;input.candidate_nodes=trial.candidate_nodes;input.candidate_edges=trial.candidate_edges;
        input.before_best=trial.before_best;input.candidate_best=trial.candidate_best;input.neutral_exploration_spent=report.feedback_neutral_explorations;
        input.next_seed=next_proposal.context.seed;
        if(!decide_native_enrichment_feedback(policy.feedback,checkpoint,input,next_proposal,trial.feedback_decision,err)){
          if(err.code!=errc::overflow)return false;
          trial.feedback_policy_error=err;err={};
          trial.feedback_decision.reason=native_enrichment_feedback_reason::unknown;
          trial.feedback_decision.generation=trial.candidate_generation;
        }
        report.last_feedback=trial.feedback_decision;
      }
    }
    const auto next_preferences=next_proposal.selection.preferences;next_proposal.selection.preferences={};
    proposal_policy=next_proposal;
    trial.strict_gain=trial.candidate_best<trial.before_best;
    if(trial.strict_gain){chosen=trial_best;report.best_total=trial.candidate_best;report.best_ua=trial.actual_ua;
      report.best_from_trial=ordinal;report.best_member_verified=false;report.best_verification=trial_verification;trial.best_retained=true;}
    const uint64_t added_nodes=trial.candidate_nodes>report.source_nodes?trial.candidate_nodes-report.source_nodes:0;
    const uint64_t added_edges=trial.candidate_edges>report.source_edges?trial.candidate_edges-report.source_edges:0;
    const bool fits=added_nodes<=policy.max_added_nodes&&added_edges<=policy.max_added_edges&&trial.candidate_payload_bytes<=policy.max_family_payload_bytes;
    bool admit=false;
    if(!eligible){finish(round.cancelled?native_enrichment_admission_stop::cancelled:native_enrichment_admission_stop::incomplete,false,round.deferred_error);}
    else if(!round.round_complete){
      admit=trial.strict_gain&&fits;
      finish(round.cancelled?native_enrichment_admission_stop::cancelled:native_enrichment_admission_stop::incomplete,false,round.deferred_error);
    }else if(!trial.strict_gain&&trial.candidate_nodes<=current->nodes.size()&&trial.candidate_edges<=current->edges.size()){
      finish(native_enrichment_admission_stop::no_growth,true);
    }else if(!fits){finish(native_enrichment_admission_stop::growth_limit,true);}
    else if(trial.strict_gain){admit=true;}
    else if(trial.feedback_decision.defer_neutral){finish(native_enrichment_admission_stop::feedback_deferred,true);}
    else if(report.neutral_admissions>=policy.max_neutral_rounds){finish(native_enrichment_admission_stop::neutral_limit,true);}
    else{admit=true;trial.neutral_admitted=true;}
    if(admit){
      current=&families[slot];chosen=trial_best;const int old_slot=current_slot;current_slot=int(slot);
      if(next_preferences.source==current)proposal_policy.selection.preferences=next_preferences;
      report.best_total=trial.candidate_best;report.best_ua=trial.actual_ua;report.family_from_trial=ordinal;report.best_from_trial=ordinal;
      report.best_member_verified=true;report.best_verification=trial_verification;report.retained_next_steering_ready=round.next_steering_ready;
      trial.family_admitted=true;trial.best_retained=true;++report.rounds_admitted;
      if(trial.strict_gain)++report.gain_admissions;else{++report.neutral_admissions;
        if(trial.feedback_decision.spend_neutral_exploration)++report.feedback_neutral_explorations;}
      if(old_slot>=0){clear_graph(families[old_slot]);clear_graph(bests[old_slot]);}
      if(retained&&ordinal==0)initial_session.reset();
    }
    if(policy.feedback.mode!=native_enrichment_feedback_mode::off&&stop.stop_requested()){
      error cause{};fail(cause,errc::resource_limit,0,"admitted feedback cancelled at joined checkpoint boundary");
      finish(native_enrichment_admission_stop::cancelled,false,cause);
    }
    trial.stop=report.stop;
    if(report.stop!=native_enrichment_admission_stop::none)break;
    if(ordinal+1==policy.max_rounds){finish(native_enrichment_admission_stop::round_limit,true);trial.stop=report.stop;}
  }
  report.family_nodes=current->nodes.size();report.family_edges=current->edges.size();
  if(!payload_bytes(*current,report.family_payload_bytes,err)||!clone_native_graph(*current,family,family_options,err)||
     !clone_native_graph(*chosen,best,best_options,err))return false;
  if(!retained){tree_fitch verifier;
    if(!verifier.initialize(best,options(query),err)||!verifier.verify(best,options(query),policy.round.assignment,err,&report.best_verification))return false;
  }
  // Exact owned clone of a genuinely checked baseline or expanded/checked
  // winner: retain that authority without repeating its full whole pass.
  if(!check_native_observations(source,best,query,err)||!native_tree_records(best,record_total,record_ua,err))return false;
  if(report.best_verification.score!=report.best_total||report.best_verification.ua_score!=report.best_ua||
     record_total!=report.best_total||record_ua!=report.best_ua)
    return fail(err,errc::invalid_graph,0,"admitted enrichment final whole checkpoint verification differs");
  if(retained_session){report.retained_session_owned_bytes=retained_session->owned_bytes();report.retained_session_peak_bytes=retained_session->peak_bytes();}
  report.family_available=true;report.checkpoint_available=true;report.source_span_preserved=true;err={};return true;
}
} // namespace ogi_phylo
