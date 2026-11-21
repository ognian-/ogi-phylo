#include <ogi_phylo/native_context_joint.hpp>
#include <ogi_phylo/native_witness.hpp>
#include <ogi_phylo/sampling.hpp>
#include "native_context_checked.hpp"
#include "native_context_joint_plan.hpp"
#include "native_context_joint_profiles.hpp"
namespace ogi_phylo {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
bool finite(uint64_t n) noexcept {return n&&n!=none;}
bool plus(uint64_t& a,uint64_t b,error& err) noexcept {return checked_add(a,b,a)||fail(err,errc::overflow,0,"joint chart count overflows");}
bool chart_valid(const dag_fitch_chart_limits& p) noexcept {
 return finite(p.max_work)&&finite(p.max_combinations)&&finite(p.max_states)&&finite(p.max_patterns)&&finite(p.max_nodes)&&finite(p.max_edges);
}
bool assignment_valid(const fitch_options& p) noexcept {
 return finite(p.tile_sites)&&p.max_active_sites!=none&&p.max_node_site_work!=none&&p.max_journal_entries!=none&&
  unsigned(p.genome_access)<=unsigned(fitch_genome_access::stream_bulk)&&unsigned(p.emission)<=unsigned(fitch_emission::transition_journal)&&
  unsigned(p.trial_scoring)<=unsigned(fitch_trial_scoring::dense_control)&&p.support_cache_rows<=fitch_support_cache_capacity;
}
bool empty(const graph& g) noexcept {
 return !g.memory&&!g.finalized&&!g.nodes.size()&&!g.edges.size()&&!g.strings.size()&&!g.samples.size()&&!g.annotations.size()&&
  !g.mutations.size()&&!g.alleles.size()&&!g.incoming.size()&&!g.outgoing.size()&&!g.topological.size();
}
struct roles {
 memory_budget query,observations,plan,plan_query,profiles,outside,outside_query,chart,chart_query,raw,verification,maps,baseline,candidate;
 roles(uint64_t n,uint64_t retained) noexcept:query{n},observations{n},plan{n},plan_query{n},profiles{n},outside{n},outside_query{n},chart{n},chart_query{n},raw{n},verification{n},maps{n},baseline{retained},candidate{retained}{}
};
}
bool native_context_joint_reservation(const native_context_joint_policy& p,uint64_t output_limit,uint64_t& out,error& err) noexcept {
 if(!chart_valid(p.chart)||!assignment_valid(p.assignment)||!finite(p.max_active_nodes)||!finite(p.max_terminals)||
    !finite(p.preparation_work)||!finite(p.profile_work)||!finite(p.expansion_work)||!finite(p.role_bytes)||!finite(p.retained_bytes)||
    !finite(p.aggregate_bytes)||!finite(output_limit))return fail(err,errc::invalid_graph,0,"joint chart needs finite policy and role limits");
 uint64_t bytes{},retained{};
 if(!checked_mul(p.role_bytes,16,bytes)||!checked_mul(p.retained_bytes,2,retained)||!checked_add(bytes,retained,bytes)||!checked_add(bytes,output_limit,bytes))
  return fail(err,errc::overflow,0,"joint chart role reservation overflows");
 if(bytes>p.aggregate_bytes)return fail(err,errc::resource_limit,bytes,"joint chart exceeds aggregate role reservation");
 out=bytes;err={};return true;
}
static bool joint_impl(const graph& family,const graph& witness,const uint64_t* requested,size_t count,
    graph& output,const load_options& options,native_context_joint_policy policy,native_context_joint_report& report,error& err,ogi::stop_token stop,const native_context_detail::checked_context_session* reuse=nullptr) noexcept {
 uint64_t reservation{},carriers[native_context_joint_capacity]{};
 if(!requested||!count||count>native_context_joint_capacity||!family.finalized||!family.memory||!witness.finalized||!witness.memory||
    !options.memory||!finite(options.memory->limit())||
    options.memory==family.memory||options.memory==witness.memory||&output==&family||&output==&witness||!empty(output)||
    !finite(options.max_nodes)||!finite(options.max_edges)||!options.workers||options.workers>256||
    options.root_boundary.storage||options.root_boundary.genome.id||options.root_boundary.genome.count)
  return fail(err,errc::invalid_graph,0,"joint chart requires1..8 carriers and fresh distinct ordinary output");
 if(reuse&&(!reuse->usable()||reuse->original()!=&witness||reuse->owns_provider(options.memory)))return fail(err,errc::invalid_graph,0,"joint prepared call needs genuine original frame and unaliased output");
 for(size_t i=0;i<count;++i)carriers[i]=requested[i];
 if(!native_context_joint_reservation(policy,options.memory->limit(),reservation,err))return false;
 const auto captured=policy.chart.cancellation;
 if(stop.stop_possible()&&captured.stop_possible()&&stop!=captured)return fail(err,errc::invalid_graph,0,"joint chart cancellation tokens differ");
 if(!stop.stop_possible())stop=captured;policy.chart.cancellation=stop;
 report=native_context_joint_report{};err={};report.attempted=true;report.baseline_check_reused=report.shared_preparation_reused=reuse!=nullptr;report.requested=count;report.reserved_bytes=reservation;
 report.source_nodes=family.nodes.size();report.source_edges=family.edges.size();report.witness_nodes=witness.nodes.size();report.witness_edges=witness.edges.size();
 for(size_t i=0;i<count;++i)report.carriers[i]=carriers[i];
 const auto began=clock_ns();roles memory{policy.role_bytes,policy.retained_bytes};
 const auto owned=[&](memory_budget& provider) noexcept {auto out=options;out.memory=&provider;out.workers=1;out.root_boundary={};return out;};
 const auto soft=[](const error& problem) noexcept {return problem.code==errc::resource_limit;};
 const auto remember=[&](const error& problem) noexcept {if(report.deferred_error.code==errc::none)report.deferred_error=problem;};
 const bool okay=[&]() noexcept {
  graph candidate;bool selected_member{};
  native_context_detail::checked_context_session local_session;const auto& context=reuse?*reuse:local_session;
  native_context_detail::checked_context_report checked{};
  report.stage=native_context_joint_stage::baseline;
  const auto original_classes=witness.reference_sequence.size?witness.reference_sequence.size:1;
  const native_context_witness_limits witness_limits{policy.chart.max_nodes,original_classes,policy.preparation_work};
  bool prepared{};
  if(reuse){prepared=true;checked=reuse->reused_receipt();}
  else {prepared=local_session.initialize(witness,owned(memory.baseline),owned(memory.query),policy.assignment,memory.observations,witness_limits,err,stop);checked=local_session.receipt();}
  const auto* shared=context.shared();const graph* selected=context.canonical();
  report.baseline_assignment=checked.assignment;report.baseline_verification=checked.verification;report.preparation_work=checked.observations.work;
  if(!checked.checked)return false;
  report.baseline_verified=true;report.baseline_total=report.best_total=checked.assignment.score;
  report.baseline_ua=report.best_ua=checked.assignment.ua_score;report.baseline_kept=true;
  const bool finished=[&]() noexcept {
   if(!prepared){if(!soft(err))return false;remember(err);return true;}
   report.original_classes=checked.observations.classes;
   report.stage=native_context_joint_stage::scaffold;uint64_t paid{};
   if(report.preparation_work==policy.preparation_work){fail(err,errc::resource_limit,report.preparation_work,"joint preparation allowance exhausted");remember(err);return true;}
   const bool disjoint=shared->disjoint_carriers(carriers,count,policy.preparation_work-report.preparation_work,paid,err,stop);
   const auto disjoint_error=err;if(!plus(report.preparation_work,paid,err))return false;err=disjoint_error;
   if(!disjoint){if(!soft(err))return false;remember(err);return true;}
   native_context_detail::joint_plan plan{memory.plan};
   const auto* data=native_context_detail::checked_context_access::data(*shared);
   if(!data)return fail(err,errc::invalid_graph,0,"joint checked original witness is unavailable");
   if(!native_context_detail::prepare_joint_plan(family,*data,carriers,count,memory.plan_query,policy,plan,report,err,stop)){
    if(!soft(err))return false;remember(err);return true;
   }
   report.stage=native_context_joint_stage::active;
   if(report.preparation_work==policy.preparation_work){fail(err,errc::resource_limit,report.preparation_work,"joint active preparation allowance exhausted");remember(err);return true;}
   native_context_detail::joint_profiles profiles{memory.profiles,plan,policy,report,stop};
   const native_context_detail::active_profile_request requested_profiles{plan.terminal_witness_nodes.data(),plan.terminal_witness_nodes.size(),policy.max_terminals,
     &native_context_detail::joint_profiles::receive,&profiles};
   native_context_boundary boundaries[native_context_joint_capacity]{};native_context_boundary* pointers[native_context_joint_capacity]{};
   native_context_boundary_report outside_reports[native_context_joint_capacity]{};native_context_boundary_batch_report batch{};
   for(size_t i=0;i<count;++i)pointers[i]=&boundaries[i];
   const native_context_boundary_limits outside_limits{policy.chart.max_nodes,policy.chart.max_nodes,original_classes,policy.preparation_work-report.preparation_work};
   const bool active_ready=native_context_detail::checked_context_access::initialize_batch(*shared,carriers,pointers,count,memory.outside,memory.outside_query,
     outside_limits,native_context_preparation_mode::active,requested_profiles,outside_reports,batch,err,stop);
   const auto active_error=err;if(!plus(report.preparation_work,batch.work,err))return false;err=active_error;
   report.active_classes=batch.active_classes;report.active_columns=batch.active_sites;report.active_baseline_cost=batch.active_identity_total;report.inactive_cost=batch.inactive_total;
   if(!active_ready){if(!soft(err))return false;remember(err);return true;}
   if(!batch.profile_ready){err=batch.profile_error;if(!soft(err))return false;remember(err);return true;}
   if(!batch.projected||!batch.active_statistics_available||profiles.active_identity!=batch.active_identity_total||profiles.active_columns!=batch.active_sites)
    return fail(err,errc::invalid_graph,0,"joint active profile ledger disagrees with checked whole classes");
   uint64_t closed{};
   if(!checked_add(batch.inactive_total,batch.active_identity_total,closed)||closed!=report.baseline_total)
    return fail(err,errc::invalid_graph,0,"joint inactive and active costs do not close checked whole baseline");
   if(!checked_add(batch.inactive_total,profiles.fringe_minima,report.fixed_offset))return fail(err,errc::overflow,0,"joint profile offset overflows");
   report.profiles_ready=true;report.stage=native_context_joint_stage::chart;
   dag_fitch_chart chart;
   const dag_fitch_chart_profile_basis basis{plan.active_nodes.data(),plan.active_nodes.size(),
     plan.terminal_source_nodes.data(),plan.terminal_source_nodes.size(),profiles.masks.data(),profiles.masks.size(),
     profiles.patterns.data(),profiles.patterns.size(),report.fixed_offset};
   bool chart_ok=chart.initialize_profiles(family,memory.chart,memory.chart_query,policy.chart,basis,report.chart,err);
   if(chart_ok&&report.chart.initialized)chart_ok=chart.solve(memory.chart_query,report.chart,err,stop);
   if(!chart_ok){if(!soft(err))return false;remember(err);return true;}
   if(report.chart.witness_available){
    if(report.chart.best_score<report.fixed_offset)return fail(err,errc::invalid_graph,0,"joint lifted value is below its fixed offset");
    report.family_value_available=report.reduced_family_value_available=true;report.lifted_family_value=report.chart.best_score;
    report.reduced_family_value=report.chart.best_score-report.fixed_offset;
   }
   report.family_bound_available=report.chart.lower_bound_available;
   report.family_value_exact=report.family_value_available&&report.chart.completed&&report.chart.optimal;
   if(!report.family_value_exact){fail(err,errc::resource_limit,report.chart.work,"joint chart stopped before exact family minimum");remember(err);return true;}
   if(report.lifted_family_value>=report.baseline_total){report.exact_nonwinner=report.completed=true;return true;}
   report.stage=native_context_joint_stage::expansion;graph raw;buffer<uint64_t> source_map{memory.raw};
   const bool emitted=chart.materialize_profile_witness(raw,owned(memory.raw),memory.chart_query,policy.expansion_work,report.materialization,err,&source_map,nullptr,stop);
   const auto emission_error=err;error inspection{};
   if(!chart.inspect(report.chart,inspection)){err=inspection;return false;}err=emission_error;
   report.expansion_work=report.materialization.work;
   if(report.expansion_work>policy.expansion_work)return fail(err,errc::invalid_graph,0,"joint emission exceeded expansion allowance");
   if(!emitted){if(!soft(err))return false;remember(err);return true;}
   report.expanded=true;
   {
    tree_sampler membership;sampling_validation_metrics embedded{};
    if(!membership.initialize(family,owned(memory.verification),err)||!membership.verify(raw,owned(memory.verification),err,&embedded)){
     if(!soft(err))return false;remember(err);return true;
    }
   }
   const auto remaining=policy.expansion_work-report.expansion_work;uint64_t cells{},whole_plan{};
   const uint64_t passes=policy.assignment.emission==fitch_emission::two_pass?3:2;
   if(!checked_mul(raw.nodes.size(),witness.reference_sequence.size,cells)||!checked_mul(cells,passes,whole_plan))
    return fail(err,errc::overflow,0,"joint whole verification numerical plan overflows");
   if(whole_plan>remaining){fail(err,errc::resource_limit,whole_plan,"joint whole verification exceeds remaining expansion allowance");remember(err);return true;}
   report.stage=native_context_joint_stage::verification;tree_fitch fitch;
   if(!fitch.initialize(raw,owned(memory.verification),err)){if(!soft(err))return false;remember(err);return true;}
   const bool assigned=fitch.reassign(candidate,owned(memory.candidate),policy.assignment,report.winner_assignment,err);
   const auto assignment_error=err;if(!plus(report.expansion_work,report.winner_assignment.node_site_cells,err))return false;err=assignment_error;
   if(report.expansion_work>policy.expansion_work)return fail(err,errc::invalid_graph,0,"joint assignment exceeded numerical plan");
   if(!assigned){if(!soft(err))return false;remember(err);return true;}
   const bool verified=fitch.verify(candidate,owned(memory.verification),policy.assignment,err,&report.winner_verification);
   const auto verification_error=err;if(!plus(report.expansion_work,report.winner_verification.node_site_cells,err))return false;err=verification_error;
   if(report.expansion_work>policy.expansion_work)return fail(err,errc::invalid_graph,0,"joint verification exceeded numerical plan");
   if(!verified){if(!soft(err))return false;remember(err);return true;}
   uint64_t literal{},ua{};
   if(!native_tree_records(candidate,literal,ua,err)||!check_native_observations(witness,candidate,memory.verification,err))return false;
   if(report.winner_assignment.score!=report.lifted_family_value||report.winner_verification.score!=report.lifted_family_value||
      literal!=report.lifted_family_value||report.winner_assignment.ua_score!=report.winner_verification.ua_score||ua!=report.winner_verification.ua_score)
    return fail(err,errc::invalid_graph,literal,"joint lifted value and independent whole TOTAL/actual-UA disagree");
   if(report.expansion_work==policy.expansion_work){fail(err,errc::resource_limit,report.expansion_work,"joint map proof has no remaining expansion allowance");remember(err);return true;}
   buffer<uint64_t> fresh_raw{memory.maps},fresh_source{memory.maps};uint64_t map_work{};
   const bool mapped=compose_native_witness_map(raw,candidate,source_map,memory.maps,fresh_raw,fresh_source,
     policy.expansion_work-report.expansion_work,map_work,err);
   const auto map_error=err;if(!plus(report.expansion_work,map_work,err))return false;err=map_error;
   if(!mapped){if(!soft(err))return false;remember(err);return true;}
   selected=&candidate;selected_member=true;report.best_total=literal;report.best_ua=ua;
   report.strict_winner=true;report.baseline_kept=false;report.completed=true;return true;
  }();
  if(!finished)return false;
  const auto previous_stage=report.stage;report.stage=native_context_joint_stage::publication;
  if(!clone_native_graph(*selected,output,options,err)||!check_native_observations(witness,output,memory.verification,err))return false;
  uint64_t literal{},ua{};if(!native_tree_records(output,literal,ua,err))return false;
  if(literal!=report.best_total||ua!=report.best_ua)return fail(err,errc::invalid_graph,literal,"joint owned output clone changed TOTAL/actual-UA");
  report.output_family_member_verified=selected_member;report.whole_verified=report.published=true;
  report.stage=report.completed?native_context_joint_stage::complete:previous_stage;return true;
 }();
 const memory_budget* owners[]{&memory.query,&memory.observations,&memory.plan,&memory.plan_query,&memory.profiles,&memory.outside,&memory.outside_query,
   &memory.chart,&memory.chart_query,&memory.raw,&memory.verification,&memory.maps,&memory.baseline,&memory.candidate};
 bool retired=true;
 for(const auto* owner:owners){
  if(owner->current())retired=false;
  if(!checked_add(report.private_peak_bytes,owner->peak(),report.private_peak_bytes))report.private_peak_bytes=none;
  if(owner->tracked_copy_bytes()==none||!checked_add(report.private_copy_bytes,owner->tracked_copy_bytes(),report.private_copy_bytes))report.private_copy_bytes=none;
 }
 report.total_ns=clock_ns()-began;report.cancelled=stop.stop_requested();
 if(!okay){
  if(err.code==errc::invalid_graph||err.code==errc::malformed){
   report.family_value_available=report.family_value_exact=report.family_bound_available=report.reduced_family_value_available=false;
  }
  return false;
 }
 if(!retired){report.published=report.whole_verified=report.completed=false;return fail(err,errc::invalid_graph,0,"joint private owners did not retire");}
 err={};return true;
}
bool run_native_context_joint_chart(const graph& family,const graph& witness,const uint64_t* carriers,size_t count,
 graph& output,const load_options& options,native_context_joint_policy policy,native_context_joint_report& report,error& problem,ogi::stop_token stop) noexcept {
 return joint_impl(family,witness,carriers,count,output,options,policy,report,problem,stop);
}
namespace native_context_detail {
bool prepared_joint(const graph& family,const uint64_t* carriers,size_t count,const checked_context_session& session,
 graph& output,const load_options& options,native_context_joint_policy policy,native_context_joint_report& report,error& problem,ogi::stop_token stop) noexcept {
 if(!session.usable()||!session.original())return fail(problem,errc::invalid_graph,0,"prepared joint requires genuine usable checked session");
 return joint_impl(family,*session.original(),carriers,count,output,options,policy,report,problem,stop,&session);
}
}
} // namespace ogi_phylo
