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
} // namespace
bool native_enrichment_admission_reservation(const native_enrichment_admission_policy& requested,
    uint64_t family_output_limit,uint64_t best_output_limit,uint64_t& bytes,uint64_t& bound,error& err) noexcept {
  err={};auto p=requested;
  if(!prepare_native_enrichment_round_policy(requested.round,true,p.round,err))return false;
  if(&bytes==&bound||!p.max_rounds||p.max_rounds>native_enrichment_max_rounds||p.max_neutral_rounds>p.max_rounds||
     p.max_added_nodes==none||p.max_added_edges==none||!finite(p.max_family_payload_bytes)||!finite(p.max_total_metered_work)||
     !finite(p.candidate_family_bytes)||!finite(p.candidate_best_bytes)||!finite(p.aggregate_bytes)||
     !finite(family_output_limit)||!finite(best_output_limit))return fail(err,errc::invalid_graph,0,"admitted enrichment requires finite bounded policy");
  uint64_t total{},work{};
  if(!native_enrichment_round_reservation(p.round,p.candidate_family_bytes,p.candidate_best_bytes,total,err,true)||!work_bound(p,work,err)||
     !add(total,p.candidate_family_bytes,err)||!add(total,p.candidate_best_bytes,err)||
     !add(total,family_output_limit,err)||!add(total,best_output_limit,err))return false;
  if(p.round.eager_reference&&(!add(total,p.round.role_bytes,err)||!add(total,p.round.role_bytes,err)))return false;
  if(total>p.aggregate_bytes)return fail(err,errc::resource_limit,0,"admitted enrichment roles exceed aggregate reservation");
  bytes=total;bound=work;return true;
}
bool run_admitted_native_enrichment(const graph& source,const graph& incumbent,
    graph& family,const load_options& family_options,graph& best,const load_options& best_options,
    native_enrichment_admission_policy policy,native_enrichment_admission_report& report,error& err,ogi::stop_token stop) noexcept {
  err={};uint64_t reserved{},bound{};
  if(&source==&family||&source==&best||&incumbent==&family||&incumbent==&best||&family==&best||!empty(family)||!empty(best)||
     !family_options.memory||!best_options.memory||family_options.memory==best_options.memory||
     family_options.memory==source.memory||family_options.memory==incumbent.memory||
     best_options.memory==source.memory||best_options.memory==incumbent.memory||!source.memory||!incumbent.memory||
     !source.finalized||!incumbent.finalized||source.root>=source.nodes.size()||
     source.nodes[source.root].genome.id||source.nodes[source.root].genome.count||
     family_options.root_boundary.storage||family_options.root_boundary.genome.id||family_options.root_boundary.genome.count||
     best_options.root_boundary.storage||best_options.root_boundary.genome.id||best_options.root_boundary.genome.count)
    return fail(err,errc::invalid_graph,0,"admitted enrichment requires fresh distinct ordinary graph ownership");
  if(!prepare_native_enrichment_round_policy(policy.round,true,policy.round,err))return false;
  if(!native_enrichment_admission_reservation(policy,family_options.memory->limit(),best_options.memory->limit(),reserved,bound,err))return false;
  const bool retained=!policy.round.eager_reference;
  const auto a=retained?policy.round.retained_enrichment.portfolio.region.chart.cancellation:policy.round.initial_chart.cancellation;
  const auto b=retained?policy.round.retained_joint.chart.cancellation:policy.round.final_chart.cancellation;
  if((stop.stop_possible()&&a.stop_possible()&&stop!=a)||(stop.stop_possible()&&b.stop_possible()&&stop!=b)||
     (a.stop_possible()&&b.stop_possible()&&a!=b))return fail(err,errc::invalid_graph,0,"admitted enrichment cancellation tokens differ");
  if(!stop.stop_possible())stop=a.stop_possible()?a:b;
  if(retained){policy.round.retained_enrichment.portfolio.region.chart.cancellation=stop;policy.round.retained_joint.chart.cancellation=stop;}
  else{policy.round.initial_chart.cancellation=stop;policy.round.final_chart.cancellation=stop;}
  report=native_enrichment_admission_report{};report.attempted=true;report.reserved_bytes=reserved;report.work_bound_per_round=bound;
  report.source_nodes=source.nodes.size();report.source_edges=source.edges.size();elapsed timer{report};
  memory_budget initial_memory{retained?policy.round.retained_joint.retained_bytes:policy.round.role_bytes},query{policy.round.role_bytes};
  memory_budget initial_observations{retained?policy.round.retained_enrichment.portfolio.shared_bytes:policy.round.role_bytes};
  memory_budget f0{policy.candidate_family_bytes},f1{policy.candidate_family_bytes};
  memory_budget b0{policy.candidate_best_bytes},b1{policy.candidate_best_bytes};
  graph initial,families[2],bests[2];memory_budget* fm[]{&f0,&f1};memory_budget* bm[]{&b0,&b1};
  const auto options=[&](memory_budget& memory) noexcept {auto out=family_options;out.memory=&memory;out.workers=1;out.root_boundary={};return out;};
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
  for(uint64_t ordinal=0;ordinal<policy.max_rounds;++ordinal){
    if(stop.stop_requested()){error cause{};fail(cause,errc::resource_limit,0,"admitted enrichment cancelled at joined boundary");finish(native_enrichment_admission_stop::cancelled,false,cause);break;}
    if(bound>policy.max_total_metered_work-report.metered_work){finish(native_enrichment_admission_stop::work_limit,true);break;}
    const unsigned slot=current_slot==0?1u:0u;clear_graph(families[slot]);clear_graph(bests[slot]);
    auto& trial=report.trials[ordinal];trial.ordinal=ordinal;trial.seed=next_seed(policy.round.context.seed,ordinal);
    trial.before_best=report.best_total;trial.source_nodes=current->nodes.size();trial.source_edges=current->edges.size();
    trial.reserved_work=bound;trial.attempted=true;++report.rounds_attempted;report.retained_next_steering_ready=false;
    auto round_policy=policy.round;round_policy.context.seed=trial.seed;error problem{};
    report.last_round=native_enrichment_round_report{};
    if(!prepare_native_enrichment_round_policy(round_policy,true,round_policy,err))return false;
    const bool okay=retained&&ordinal==0?
      native_context_detail::run_retained_enrichment_round(*current,*initial_session.original(),families[slot],options(*fm[slot]),
        bests[slot],options(*bm[slot]),round_policy,report.last_round,problem,stop,&initial_session):
      run_native_enrichment_round(*current,chosen,families[slot],options(*fm[slot]),bests[slot],options(*bm[slot]),
        round_policy,report.last_round,problem,stop);
    const auto& round=report.last_round;uint64_t actual{};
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
    trial.candidate_best=round.best_total;trial.actual_ua=round.best_ua;trial.strict_gain=round.best_total<report.best_total;
    trial.candidate_nodes=families[slot].nodes.size();trial.candidate_edges=families[slot].edges.size();
    if(!payload_bytes(families[slot],trial.candidate_payload_bytes,err))return false;
    if(trial.strict_gain){chosen=&bests[slot];report.best_total=round.best_total;report.best_ua=round.best_ua;
      report.best_from_trial=ordinal;report.best_member_verified=false;report.best_verification=round.best_verification;trial.best_retained=true;}
    const bool eligible=round.union_complete&&!round.source_family_fallback;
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
    else if(report.neutral_admissions>=policy.max_neutral_rounds){finish(native_enrichment_admission_stop::neutral_limit,true);}
    else{admit=true;trial.neutral_admitted=true;}
    if(admit){
      current=&families[slot];chosen=&bests[slot];const int old_slot=current_slot;current_slot=int(slot);
      report.best_total=round.best_total;report.best_ua=round.best_ua;report.family_from_trial=ordinal;report.best_from_trial=ordinal;
      report.best_member_verified=true;report.best_verification=round.best_verification;report.retained_next_steering_ready=round.next_steering_ready;
      trial.family_admitted=true;trial.best_retained=true;++report.rounds_admitted;
      if(trial.strict_gain)++report.gain_admissions;else ++report.neutral_admissions;
      if(old_slot>=0){clear_graph(families[old_slot]);clear_graph(bests[old_slot]);}
      if(retained&&ordinal==0)initial_session.reset();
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
  report.family_available=true;report.checkpoint_available=true;report.source_span_preserved=true;err={};return true;
}
} // namespace ogi_phylo
