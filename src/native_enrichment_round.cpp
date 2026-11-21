#include <ogi_phylo/native_enrichment_round.hpp>
#include <ogi_phylo/native_witness.hpp>
#include <ogi_phylo/sampling.hpp>
#include <ogi/new.hpp>
#include "native_enrichment_retained.hpp"
namespace ogi_phylo {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
bool finite(uint64_t n) noexcept {return n&&n!=none;}
void clear_graph(graph& g) noexcept {g.~graph();::new(&g) graph{};}
bool empty(const graph& g) noexcept {return !g.memory&&!g.finalized&&!g.nodes.size()&&!g.edges.size();}
bool valid_policy(const native_enrichment_round_policy& p) noexcept {
  const auto chart=[](const dag_fitch_chart_limits& c) noexcept {return finite(c.max_work)&&finite(c.max_combinations)&&finite(c.max_states)&&finite(c.max_patterns)&&finite(c.max_nodes)&&finite(c.max_edges);};
  const auto& t=p.tension;const auto& q=p.targets;const auto& c=p.context;const auto& a=p.assignment;
  return chart(p.initial_chart)&&chart(p.final_chart)&&finite(t.max_work)&&finite(t.max_source_nodes)&&finite(t.max_source_edges)&&
    finite(t.max_witness_nodes)&&finite(t.max_patterns)&&finite(t.max_rows)&&finite(q.min_leaves)&&finite(q.max_leaves)&&q.min_leaves<=q.max_leaves&&
    finite(q.max_hot_carriers)&&finite(q.max_targets)&&q.max_targets<=native_enrichment_max_targets&&q.coverage_targets<=q.max_targets&&
    finite(q.max_witness_nodes)&&finite(q.max_work)&&unsigned(c.engine)<=unsigned(native_context_engine::incremental)&&c.starts<=native_context_max_starts&&
    c.rounds!=none&&finite(c.sampled_targets)&&finite(c.max_target_leaves)&&finite(c.max_nodes)&&finite(c.max_classes)&&finite(c.max_work)&&
    finite(c.max_trials)&&finite(c.max_accepts)&&finite(c.max_nni_steps)&&finite(c.max_publication_work)&&c.max_scan_ns!=none&&
    c.outcomes.max_count<=native_context_max_outcomes&&(c.outcomes.max_count<=1||
      (finite(c.outcomes.max_bytes)&&finite(c.outcomes.max_work)&&finite(c.outcomes.max_publication_work)&&c.outcomes.max_regret!=none))&&
    finite(a.tile_sites)&&a.max_active_sites!=none&&a.max_node_site_work!=none&&a.max_journal_entries!=none&&
    unsigned(a.genome_access)<=unsigned(fitch_genome_access::stream_bulk)&&unsigned(a.emission)<=unsigned(fitch_emission::transition_journal)&&
    unsigned(a.trial_scoring)<=unsigned(fitch_trial_scoring::dense_control)&&a.support_cache_rows<=fitch_support_cache_capacity&&
    (!a.numeric_source_removal||(finite(a.numeric_source_records)&&finite(a.numeric_source_bytes)&&finite(a.numeric_source_work)));
}
struct roles {
  memory_budget chart,scratch,raw,baseline,maps,tension,context,query,candidate,check0,check1,verification,merge;
  roles(uint64_t n,uint64_t m) noexcept:chart{n},scratch{n},raw{n},baseline{n},maps{n},tension{n},context{n},query{n},candidate{n},check0{n},check1{n},verification{n},merge{m}{}
};
struct observe_roles {
  roles& memory;native_enrichment_round_report& report;uint64_t began{clock_ns()};
  ~observe_roles(){
    memory_budget* all[]{&memory.chart,&memory.scratch,&memory.raw,&memory.baseline,&memory.maps,&memory.tension,&memory.context,&memory.query,&memory.candidate,&memory.check0,&memory.check1,&memory.verification,&memory.merge};
    for(const auto* b:all){report.private_peak_bytes+=b->peak();uint64_t copies{};
      if(checked_add(report.private_copy_bytes,b->tracked_copy_bytes(),copies))report.private_copy_bytes=copies;
      else{report.private_copy_bytes=none;report.copy_counter_saturated=true;}}
    uint64_t retained_peak{};
    for(uint64_t i=0;i<report.attempted_targets&&i<native_enrichment_max_targets;++i){
      const auto& o=report.targets[i].search.outcomes;
      if(o.peak_bytes>retained_peak)retained_peak=o.peak_bytes;
    }
    report.private_peak_bytes+=retained_peak;
    report.total_ns=clock_ns()-began;
  }
};
struct round_state {
  const graph& source;const load_options& family_options;const load_options& best_options;
  native_enrichment_round_policy& policy;native_enrichment_round_report& report;roles& memory;ogi::stop_token stop;
  graph baseline,checkpoints[2];const graph* chosen{};uint64_t chosen_total{},chosen_ua{};
  merge_dag merger;bool merge_ready{},deferred{};
  load_options options(memory_budget& budget) const noexcept {auto out=family_options;out.memory=&budget;out.workers=1;out.root_boundary={};return out;}
  bool cancelled(error& err) noexcept {
    if(!stop.stop_requested())return false;
    report.cancelled=true;fail(err,errc::resource_limit,0,"native enrichment cancelled at a joined stage boundary");return true;
  }
  void defer(const error& cause) noexcept {if(!deferred){report.deferred_error=cause;deferred=true;}if(stop.stop_requested())report.cancelled=true;}
  bool totals(const graph& g,uint64_t expected,uint64_t ua,error& err) noexcept {
    uint64_t total{},actual{};return native_tree_records(g,total,actual,err)&&
      ((total==expected&&actual==ua)||fail(err,errc::invalid_graph,0,"native enrichment whole record score differs"));
  }
  bool preserve(const graph& g,uint64_t total,uint64_t ua,error& err,bool equal=false) noexcept {
    if(chosen&&(total>chosen_total||(!equal&&total==chosen_total)))return true;
    const auto slot=chosen==&checkpoints[0]?1u:0u;auto& out=checkpoints[slot];
    clear_graph(out);const auto opt=options(slot?memory.check1:memory.check0);
    if(!clone_native_graph(g,out,opt,err)||!totals(out,total,ua,err)||!check_native_observations(source,out,memory.verification,err)){clear_graph(out);return false;}
    const auto* old=chosen;chosen=&out;chosen_total=total;chosen_ua=ua;
    if(old==&checkpoints[0]&&slot!=0)clear_graph(checkpoints[0]);
    if(old==&checkpoints[1]&&slot!=1)clear_graph(checkpoints[1]);
    report.best_total=total;report.best_ua=ua;return true;
  }
  bool verify_tree(const graph& g,fitch_validation_metrics& verified,error& err) noexcept {
    tree_fitch fitch;return fitch.initialize(g,options(memory.scratch),err)&&
      fitch.verify(g,options(memory.verification),policy.assignment,err,&verified)&&
      totals(g,verified.score,verified.ua_score,err)&&check_native_observations(source,g,memory.verification,err);
  }
  bool assigned(const graph& raw,graph& out,memory_budget& provider,fitch_metrics& assigned_metrics,
      fitch_validation_metrics& verified,error& err) noexcept {
    tree_fitch fitch;return fitch.initialize(raw,options(memory.scratch),err)&&
      fitch.reassign(out,options(provider),policy.assignment,assigned_metrics,err)&&
      fitch.verify(out,options(memory.verification),policy.assignment,err,&verified)&&
      ((assigned_metrics.score==verified.score&&assigned_metrics.ua_score==verified.ua_score)||
       fail(err,errc::invalid_graph,0,"native enrichment whole assignment and verification differ"))&&
      totals(out,verified.score,verified.ua_score,err)&&check_native_observations(source,out,memory.verification,err);
  }
  bool witness(const graph& input,dag_fitch_chart& chart,graph& out,memory_budget& provider,
      buffer<uint64_t>& mapping,dag_fitch_chart_metrics& metrics,dag_fitch_chart_witness_metrics& emitted,
      fitch_metrics& assigned_metrics,fitch_validation_metrics& verified,error& err) noexcept {
    graph raw;buffer<uint64_t> raw_map{memory.maps},fresh_raw{memory.maps};
    const bool materialized=chart.materialize_source_witness(raw,options(memory.raw),memory.scratch,emitted,err,&raw_map,nullptr,stop);
    const auto materialization_error=err;error inspection{};
    if(!chart.inspect(metrics,inspection)){err=inspection;return false;}
    err=materialization_error;if(!materialized)return false;
    tree_sampler embedding;sampling_validation_metrics checked{};
    if(!embedding.initialize(input,options(memory.scratch),err)||!embedding.verify(raw,options(memory.scratch),err,&checked)||
       !assigned(raw,out,provider,assigned_metrics,verified,err))return false;
    uint64_t map_paid{};
    if(verified.score!=metrics.best_score)return fail(err,errc::invalid_graph,0,"native enrichment chart witness differs from whole Fitch");
    const bool mapped=compose_native_witness_map(raw,out,raw_map,memory.maps,fresh_raw,mapping,policy.map_work,map_paid,err);
    const auto mapping_error=err;
    if(!checked_add(report.map_work,map_paid,report.map_work))return fail(err,errc::overflow,0,"native enrichment aggregate map work overflows");
    if(!mapped){err=mapping_error;return false;}
    return chart.inspect(metrics,err);
  }
  bool steering(const graph& input,const graph& witness_graph,const buffer<uint64_t>& mapping,uint64_t total,
      dag_fitch_chart& chart,dag_witness_tension_metrics& tension,context_target_report& plan,
      buffer<context_target>& targets,error& err) noexcept {
    buffer<dag_witness_tension_row> rows{memory.tension};
    if(!compute_dag_witness_tension(chart,input,input,witness_graph,mapping.data(),mapping.size(),total,
         memory.query,policy.tension,rows,tension,err,stop))return false;
    if(!tension.completed||!tension.telescoping_verified||!tension.witness_total_verified||
       tension.final_clamped_total!=total||tension.initial_lower_bound>total||tension.tau_sum!=total-tension.initial_lower_bound)
      return fail(err,errc::invalid_graph,0,"native enrichment tension does not close checked witness");
    report.stage=&plan==&report.initial_plan?native_enrichment_stage::initial_plan:native_enrichment_stage::next_plan;
    return plan_context_targets(witness_graph,rows.data(),rows.size(),memory.query,policy.targets,targets,plan,err,stop)&&
      (plan.completed||fail(err,errc::resource_limit,0,"native enrichment target plan incomplete"));
  }
  bool initial(buffer<context_target>& targets,error& err) noexcept {
    report.stage=native_enrichment_stage::initial_chart;dag_fitch_chart chart;
    if(cancelled(err)||!chart.initialize(source,source,memory.chart,memory.scratch,policy.initial_chart,report.initial_chart,err))return false;
    if(!report.initial_chart.initialized)return fail(err,errc::resource_limit,0,"native enrichment initial chart preparation incomplete");
    const bool ready=policy.seed_basis?chart.seed_witness(memory.scratch,report.initial_chart,err,stop):chart.solve(memory.scratch,report.initial_chart,err,stop);
    if(!ready)return false;
    if(!report.initial_chart.witness_available||(!policy.seed_basis&&(!report.initial_chart.completed||!report.initial_chart.optimal)))
      return fail(err,errc::resource_limit,0,"native enrichment initial requested witness basis incomplete");
    report.stage=native_enrichment_stage::initial_witness;buffer<uint64_t> mapping{memory.maps};
    if(!witness(source,chart,baseline,memory.baseline,mapping,report.initial_chart,report.initial_materialization,
        report.baseline_assignment,report.baseline_verification,err))return false;
    report.baseline_verified=true;report.baseline_total=report.baseline_verification.score;report.baseline_ua=report.baseline_verification.ua_score;
    chosen=&baseline;chosen_total=report.baseline_total;chosen_ua=report.baseline_ua;
    report.best_total=chosen_total;report.best_ua=chosen_ua;report.best_individual_total=chosen_total;
    report.stage=native_enrichment_stage::initial_tension;
    return steering(source,baseline,mapping,chosen_total,chart,report.initial_tension,report.initial_plan,targets,err);
  }
  bool prior(const graph* incumbent,error& err) noexcept {
    if(!incumbent)return true;
    fitch_metrics assigned_metrics{};fitch_validation_metrics verified{};
    if(!assigned(*incumbent,checkpoints[0],memory.check0,assigned_metrics,verified,err))return false;
    report.incumbent_verified=true;
    if(verified.score<chosen_total){chosen=&checkpoints[0];chosen_total=verified.score;chosen_ua=verified.ua_score;report.best_total=chosen_total;report.best_ua=chosen_ua;}
    if(verified.score<report.best_individual_total)report.best_individual_total=verified.score;
    return true;
  }
  bool begin_merge(const graph* incumbent,error& err) noexcept {
    if(!merger.initialize(options(memory.merge),err)||!merger.add(source,err))return false;
    merge_ready=true;
    if(incumbent){if(!merger.add(checkpoints[0],err))return false;report.incumbent_union_added=true;++report.ingested_trees;}
    return true;
  }
  bool accept(const graph& value,uint64_t total,uint64_t ua,native_enrichment_target_report& target,bool extra,error& err) noexcept {
    if(!totals(value,total,ua,err)||!check_native_observations(source,value,memory.verification,err)||!preserve(value,total,ua,err))return false;
    target.whole_checkpoint_available=true;
    if(total<report.best_individual_total)report.best_individual_total=total;
    if(!merge_ready||!merger.usable())return fail(err,errc::resource_limit,0,"native enrichment union unavailable after refused ingestion");
    if(!merger.add(value,err))return false;
    ++report.ingested_trees;
    if(extra){++target.extra_ingested;++report.extra_ingested;}else{++target.primary_ingested;++report.primary_ingested;}
    return true;
  }
  struct sink {
    round_state* self{};native_enrichment_target_report* target{};error problem{};
    static bool receive(void* opaque,const graph& value,const native_context_outcome& outcome,error& err) noexcept {
      auto& in=*static_cast<sink*>(opaque);
      if(outcome.score!=outcome.assignment.score||outcome.score!=outcome.verification.score||
         outcome.ua_score!=outcome.assignment.ua_score||outcome.ua_score!=outcome.verification.ua_score)
        return fail(err,errc::invalid_graph,0,"native enrichment outcome is not whole verified");
      if(in.self->accept(value,outcome.score,outcome.ua_score,*in.target,true,err))return true;
      in.problem=err;return false;
    }
  };
  bool contexts(const buffer<context_target>& targets,error& err) noexcept {
    report.stage=native_enrichment_stage::contexts;report.selected=targets.size();report.all_contexts_complete=true;
    struct complete_guard {native_enrichment_round_report& report;~complete_guard(){if(report.attempted_targets!=report.selected)report.all_contexts_complete=false;}} complete{report};
    for(size_t i=0;i<targets.size();++i)report.targets[i].selected=targets[i];
    for(size_t i=0;i<targets.size();++i){
      if(cancelled(err))return false;
      auto& target=report.targets[i];target.selected=targets[i];target.attempted=true;++report.attempted_targets;
      graph primary;auto limits=policy.context;sink borrowed{this,&target};
      limits.outcome_sink=sink::receive;limits.outcome_context=&borrowed;
      const bool okay=search_native_context(baseline,target.selected.witness_node,memory.context,memory.query,
        primary,options(memory.candidate),limits,target.search,err,stop);
      report.all_contexts_complete=report.all_contexts_complete&&target.search.completed;
      if(!okay)return false;
      if(!target.search.published||!target.search.whole_verified)return fail(err,errc::invalid_graph,i,"native enrichment primary lacks whole checkpoint authority");
      const bool primary_okay=accept(primary,target.search.score,target.search.ua_score,target,false,err);
      if(!primary_okay){if(borrowed.problem.code!=errc::none)err=borrowed.problem;return false;}
      if(borrowed.problem.code!=errc::none){err=borrowed.problem;return false;}
      if(target.search.outcomes.sink_error.code!=errc::none){err=target.search.outcomes.sink_error;return false;}
    }
    return true;
  }
  bool snapshot(graph& family,error& err) noexcept {
    report.stage=native_enrichment_stage::merge_snapshot;
    if(merge_ready&&merger.usable()){
      if(!merger.snapshot(family,family_options,err)||!restore_native_reference_id(family,source,memory.query,err))return false;
      report.union_complete=!deferred;
    }else{
      if(!clone_native_graph(source,family,family_options,err))return false;
      report.source_family_fallback=true;report.union_complete=false;
    }
    report.family_available=true;report.family_nodes=family.nodes.size();report.family_edges=family.edges.size();return true;
  }
  bool final(graph& family,error& err) noexcept {
    report.stage=native_enrichment_stage::final_chart;dag_fitch_chart chart;
    if(cancelled(err)||!chart.initialize(family,family,memory.chart,memory.scratch,policy.final_chart,report.final_chart,err))return false;
    if(!report.final_chart.initialized)return fail(err,errc::resource_limit,0,"native enrichment final chart preparation incomplete");
    if(!chart.solve(memory.scratch,report.final_chart,err,stop))return false;
    if(!report.final_chart.witness_available)return fail(err,errc::resource_limit,0,"native enrichment final chart has no coherent witness");
    report.stage=native_enrichment_stage::final_witness;graph value;buffer<uint64_t> mapping{memory.maps};
    fitch_metrics assigned_metrics{};fitch_validation_metrics verified{};
    if(!witness(family,chart,value,memory.candidate,mapping,report.final_chart,report.final_materialization,assigned_metrics,verified,err))return false;
    report.final_family_witness_verified=true;report.final_family_witness_total=verified.score;report.final_family_witness_ua=verified.ua_score;
    if(!preserve(value,verified.score,verified.ua_score,err,report.final_chart.completed&&report.final_chart.optimal))return false;
    if(!report.final_chart.completed||!report.final_chart.optimal)return fail(err,errc::resource_limit,0,"native enrichment final chart stopped before exact span minimum");
    if(verified.score>report.best_individual_total)return fail(err,errc::invalid_graph,0,"native enrichment exact union optimum exceeds admitted individual");
    report.final_span_optimum_available=true;report.chart_gain_available=true;report.additional_chart_gain=report.best_individual_total-verified.score;
    report.stage=native_enrichment_stage::next_tension;buffer<context_target> next{memory.maps};
    if(!steering(family,value,mapping,verified.score,chart,report.next_tension,report.next_plan,next,err))return false;
    if(next.size()>native_enrichment_max_targets)return fail(err,errc::invalid_graph,0,"native enrichment refresh target extent exceeds report");
    report.next_selected=next.size();for(size_t i=0;i<next.size();++i)report.next_targets[i]=next[i];
    report.next_steering_ready=true;report.round_complete=true;return true;
  }
  bool publish_best(graph& output,error& err) noexcept {
    if(!chosen)return fail(err,errc::invalid_graph,0,"native enrichment has no checked incumbent to publish");
    if(!clone_native_graph(*chosen,output,best_options,err)||!verify_tree(output,report.best_verification,err)||
       report.best_verification.score!=chosen_total||report.best_verification.ua_score!=chosen_ua)
      return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"native enrichment output checkpoint score differs");
    report.best_total=chosen_total;report.best_ua=chosen_ua;report.checkpoint_available=true;return true;
  }
};
} // namespace
bool prepare_native_enrichment_round_policy(const native_enrichment_round_policy& requested,bool has_incumbent,
    native_enrichment_round_policy& out,error& err) noexcept {
  if(has_incumbent&&!requested.eager_reference)return native_context_detail::prepare_retained_round_policy(requested,out,err);
  if(!valid_policy(requested))return fail(err,errc::invalid_graph,0,"invalid eager enrichment policy");
  out=requested;err={};return true;
}
bool native_enrichment_round_reservation(const native_enrichment_round_policy& requested,
    uint64_t family_limit,uint64_t best_limit,uint64_t& bytes,error& err,bool has_incumbent) noexcept {
  native_enrichment_round_policy policy{};
  if(!prepare_native_enrichment_round_policy(requested,has_incumbent,policy,err))return false;
  if(has_incumbent&&!policy.eager_reference)return native_context_detail::retained_round_reservation(policy,family_limit,best_limit,bytes,err);
  uint64_t out{},next{};
  if(!valid_policy(policy)||!finite(policy.role_bytes)||!finite(policy.merge_bytes)||!finite(policy.aggregate_bytes)||!finite(family_limit)||!finite(best_limit)||
     !finite(policy.map_work)||!finite(policy.targets.max_targets)||policy.targets.max_targets>native_enrichment_max_targets||
     policy.context.outcome_sink||policy.context.outcome_context)
    return fail(err,errc::invalid_graph,0,"invalid native enrichment private reservation policy");
  if(!checked_mul(12,policy.role_bytes,out)||!checked_add(out,policy.merge_bytes,next)||!checked_add(next,family_limit,out)||
     !checked_add(out,best_limit,next))return fail(err,errc::overflow,0,"native enrichment private reservation overflows");
  if(policy.context.outcomes.max_count>1){
    if(!finite(policy.context.outcomes.max_bytes)||policy.context.outcomes.max_count>native_context_max_outcomes)
      return fail(err,errc::invalid_graph,0,"invalid native enrichment retention reservation");
    if(!checked_add(next,policy.context.outcomes.max_bytes,out))return fail(err,errc::overflow,0,"native enrichment retention reservation overflows");
    next=out;
  }
  if(next>policy.aggregate_bytes)return fail(err,errc::resource_limit,0,"native enrichment role limits exceed aggregate reservation");
  bytes=next;return true;
}
bool run_native_enrichment_round(const graph& source,const graph* incumbent,
    graph& family,const load_options& family_options,graph& best,const load_options& best_options,
    native_enrichment_round_policy policy,native_enrichment_round_report& report,error& err,ogi::stop_token stop) noexcept {
  native_enrichment_round_policy effective{};
  if(!prepare_native_enrichment_round_policy(policy,incumbent!=nullptr,effective,err))return false;
  policy=effective;
  if(incumbent&&!policy.eager_reference)return native_context_detail::run_retained_enrichment_round(source,*incumbent,
    family,family_options,best,best_options,policy,report,err,stop);
  err={};uint64_t reserved{};
  if(&source==&family||&source==&best||&family==&best||incumbent==&family||incumbent==&best||
     !empty(family)||!empty(best)||!family_options.memory||!best_options.memory||
     family_options.memory==best_options.memory||family_options.memory==source.memory||best_options.memory==source.memory||
     (incumbent&&(family_options.memory==incumbent->memory||best_options.memory==incumbent->memory))||
     !source.finalized||!source.memory||source.root>=source.nodes.size()||source.nodes[source.root].genome.id||source.nodes[source.root].genome.count||
     family_options.root_boundary.storage||family_options.root_boundary.genome.id||family_options.root_boundary.genome.count||
     best_options.root_boundary.storage||best_options.root_boundary.genome.id||best_options.root_boundary.genome.count)
    return fail(err,errc::invalid_graph,0,"native enrichment requires distinct fresh complete ordinary ownership");
  if(!native_enrichment_round_reservation(policy,family_options.memory->limit(),best_options.memory->limit(),reserved,err))return false;
  const auto a=policy.initial_chart.cancellation,b=policy.final_chart.cancellation;
  if((stop.stop_possible()&&a.stop_possible()&&stop!=a)||(stop.stop_possible()&&b.stop_possible()&&stop!=b)||
     (a.stop_possible()&&b.stop_possible()&&a!=b))return fail(err,errc::invalid_graph,0,"native enrichment stage cancellation tokens differ");
  if(!stop.stop_possible())stop=a.stop_possible()?a:b;
  policy.initial_chart.cancellation=stop;policy.final_chart.cancellation=stop;
  report=native_enrichment_round_report{};report.attempted=true;report.reserved_bytes=reserved;
  roles memory{policy.role_bytes,policy.merge_bytes};observe_roles observed{memory,report};
  round_state state{source,family_options,best_options,policy,report,memory,stop};
  buffer<context_target> targets{memory.maps};
  const bool initial=state.initial(targets,err);
  if(!initial){if(!report.baseline_verified)return false;state.defer(err);}
  report.selected=targets.size();for(size_t i=0;i<targets.size();++i)report.targets[i].selected=targets[i];
  if(!state.prior(incumbent,err))return false;
  if(!state.begin_merge(incumbent,err))state.defer(err);
  else if(!state.deferred&&!state.contexts(targets,err))state.defer(err);
  if(!state.snapshot(family,err)){
    state.defer(err);clear_graph(family);
    if(!clone_native_graph(source,family,family_options,err))return false;
    report.source_family_fallback=true;report.union_complete=false;report.family_available=true;
    report.family_nodes=family.nodes.size();report.family_edges=family.edges.size();
  }
  if(!state.deferred&&!state.final(family,err))state.defer(err);
  report.merger=state.merger.metrics;
  const auto last_stage=report.stage;report.stage=native_enrichment_stage::publication;
  if(!state.publish_best(best,err))return false;
  report.stage=report.round_complete?native_enrichment_stage::complete:last_stage;
  err={};return true;
}
} // namespace ogi_phylo
