#include <ogi_phylo/rs_local_scaffold_domain.hpp>
#include "rs_local_contributor_domain_internal.hpp"
#include "rs_local_scaffold_materialize.hpp"
#include "rs_local_experiment_internal.hpp"
#include "rs_local_contributor_ownership.hpp"
#include "rs_local_endpoint_stage_internal.hpp"

namespace ogi_phylo {
namespace {namespace local=rs_local_contributor_detail;
using control=rs_conditional_chart_detail::configuration_access;
uint64_t minimum(uint64_t a,uint64_t b) noexcept{return a<b?a:b;}
}
bool rs_local_domain::initialize_scaffold_experiment(const rs_fold& source,rs_scaffold_nni_spec spec,
    const rs_conditional_port_spec* plan,size_t plan_count,rs_chart_band band,uint64_t primary,uint64_t seed,
    rs_locus_trajectory_limits policy,rs_local_domain_allowances allowances,rs_local_domain_budgets budgets,
    const load_options& output,rs_scaffold_nni_limits requested,rs_local_scaffold_metrics& report,error& err) noexcept {
  return initialize_scaffold_selected(source,spec,plan,plan_count,band,primary,seed,policy,allowances,budgets,
    output,requested,report,err,false);
}
bool rs_local_domain::initialize_scaffold_spr_experiment(const rs_fold& source,rs_scaffold_nni_spec spec,
    const rs_conditional_port_spec* plan,size_t plan_count,rs_chart_band band,uint64_t primary,uint64_t seed,
    rs_locus_trajectory_limits policy,rs_local_domain_allowances allowances,rs_local_domain_budgets budgets,
    const load_options& output,rs_scaffold_spr_limits requested,rs_local_scaffold_metrics& report,error& err) noexcept {
  const rs_scaffold_nni_limits shared{requested.kernel,requested.max_atoms,requested.max_neighborhoods,requested.max_candidates,requested.retain};
  return initialize_scaffold_selected(source,spec,plan,plan_count,band,primary,seed,policy,allowances,budgets,
    output,shared,report,err,true);
}
bool rs_local_domain::initialize_scaffold_selected(const rs_fold& source,rs_scaffold_nni_spec spec,
    const rs_conditional_port_spec* plan,size_t plan_count,rs_chart_band band,uint64_t primary,uint64_t seed,
    rs_locus_trajectory_limits policy,rs_local_domain_allowances allowances,rs_local_domain_budgets budgets,
    const load_options& output,rs_scaffold_nni_limits requested,rs_local_scaffold_metrics& report,error& err,bool rooted_spr) noexcept {
  report={};err={};report.domain.allowances=allowances;report.rooted_spr=rooted_spr;
  if(data_||policy.experiment!=rs_locus_experiment_kind::scaffold||!source.usable()||source.root()==local::none||
     !rs_local_domain_access::valid_budgets(budgets,output,err))
    return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"scaffold needs a fresh explicit domain");
  bool envelope_port{};
  for(size_t i=0;i<plan_count;++i){if(!plan)return fail(err,errc::invalid_graph,0,"scaffold PLAN is absent");
    if(plan[i].carrier_cut==spec.envelope)envelope_port=true;}
  if(!envelope_port)return fail(err,errc::invalid_graph,spec.envelope,"scaffold PLAN must retain its envelope");
  if(!allowances.work_limit||allowances.work_limit>2000000000000ULL||allowances.work_spent>allowances.work_limit||
     !allowances.persistence_limit||allowances.persistence_limit>2000000000000ULL||allowances.persistence_spent>allowances.persistence_limit)
    return fail(err,errc::invalid_graph,0,"scaffold needs explicit cumulative W/P");
  rs_local_experiment_geometry geometry{};
  if(!local::policy_geometry(policy,geometry,err))return false;
  if(source.node_count()>policy.search.local.max_nodes||band.min_leaves<2||
     band.min_leaves>band.max_leaves||band.max_leaves>=source.observations().leaf_count())
    return fail(err,errc::resource_limit,0,"scaffold source or PLAN band exceeds geometry");
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept{(void)cancellation.request_stop();};
  ogi::stop_callback policy_stop{policy.search.local.kernel.cancellation,stop},request_stop{requested.kernel.cancellation,stop};
  policy.search.local.kernel.cancellation=cancellation.get_token();requested.kernel.cancellation=cancellation.get_token();
  const auto entry=allowances.work_spent;
  const auto operation=minimum(local::experiment_work_ceiling,minimum(requested.kernel.work.max_work,
    minimum(policy.search.local.kernel.work.max_work,allowances.work_limit-entry)));
  auto limits=policy.search.local.kernel;
  limits.max_classes=minimum(limits.max_classes,requested.kernel.max_classes);
  limits.tile_classes=minimum(limits.tile_classes,requested.kernel.tile_classes);
  limits.cancellation=requested.kernel.cancellation;
  if(!operation||!limits.max_classes||!limits.tile_classes||limits.max_classes<source.observations().class_count())
    return fail(err,errc::resource_limit,0,"scaffold numerical policy does not cover source");
  const auto remaining=[&]() noexcept {auto result=limits;const auto spent=allowances.work_spent-entry;
    result.work.max_work=spent<=operation?operation-spent:0;return result;};
  const auto consume=[&](uint64_t amount) noexcept {const auto used=allowances.work_spent-entry;
    if(used>operation||amount>operation-used||amount>allowances.work_limit-allowances.work_spent)
      return fail(err,errc::overflow,amount,"scaffold phase exceeded WORK");
    allowances.work_spent+=amount;if(data_)data_->cursor.acquisition.spent=allowances.work_spent;
    report.domain.allowances=allowances;return true;};
  struct endpoint_control_context {
    const decltype(remaining)& get_limits;
    const decltype(consume)& charge;
    bool& cancelled;
  } endpoint_context{remaining,consume,report.cancelled};
  const local::endpoint_stage_control endpoint_control{&endpoint_context,
    [](void* context) noexcept {
      return static_cast<endpoint_control_context*>(context)->get_limits();
    },[](void* context,uint64_t work,bool cancelled) noexcept {
      auto& binding=*static_cast<endpoint_control_context*>(context);binding.cancelled|=cancelled;
      return binding.charge(work);
    },nullptr};
  memory_budget* roles[]{budgets.controller,budgets.domain,budgets.observations,budgets.context,
    budgets.local_owner,budgets.scratch,budgets.primary,budgets.alternate};
  uint64_t before[8]{};for(unsigned i=0;i<8;++i)before[i]=roles[i]->tracked_copy_bytes();
  report.attempted=true;
  const bool done=[&]() noexcept {
    buffer<uint64_t> protection{*budgets.controller,true};uint64_t used{};bool stopped{};
    auto first=remaining();local::meter work{first,used,stopped,err};
    if((spec.required_count&&!spec.required)||spec.required_count==__SIZE_MAX__||
       !work.take()||!protection.reserve(spec.required_count+1,err)){(void)consume(used);return false;}
    for(size_t i=0;i<spec.required_count;++i){if(!work.take()||!protection.push(spec.required[i],err)){(void)consume(used);return false;}
      budgets.controller->note_copy(sizeof(uint64_t));}
    bool already{};for(const auto cut:protection){if(!work.take()){(void)consume(used);return false;}if(cut==primary)already=true;}
    if(!already){if(!work.take()||!protection.push(primary,err)){(void)consume(used);return false;}budgets.controller->note_copy(sizeof(uint64_t));}
    if(!consume(used))return false;
    spec.required=protection.data();spec.required_count=protection.size();
    uint64_t per{},edges{},whole{},reserve{},metadata{};
    if(!checked_mul(source.alternative_count(),4,edges)||!checked_add(source.observations().leaf_count(),edges,per)||
       !checked_add(per,1,per)||!checked_mul(per,source.observations().class_count(),whole)||
       !checked_mul(whole,6,reserve)||!checked_mul(source.node_count(),128,metadata)||!checked_add(reserve,metadata,reserve))
      return fail(err,errc::overflow,0,"scaffold publication reservation overflows");
    auto numerical=requested;numerical.kernel=remaining();
    if(numerical.kernel.work.max_work<=reserve)
      return fail(err,errc::resource_limit,reserve,"scaffold needs preparation/publication headroom");
    numerical.kernel.work.max_work-=reserve;
    numerical.max_candidates=minimum(numerical.max_candidates,local::experiment_joint_ceiling(policy));
    rs_scaffold_nni engine;rs_scaffold_spr spr_engine;bool searched{};
    if(rooted_spr){
      const rs_scaffold_spr_limits selected{numerical.kernel,numerical.max_atoms,numerical.max_neighborhoods,numerical.max_candidates,numerical.retain};
      rs_scaffold_spr_metrics metrics{};
      searched=spr_engine.initialize(source,spec,{budgets.local_owner,budgets.context,budgets.scratch},selected,metrics,err);
      report.scaffold=metrics.search;report.spr=metrics.spr;
    }else searched=engine.initialize(source,spec,{budgets.local_owner,budgets.context,budgets.scratch},numerical,report.scaffold,err);
    const auto endpoint=[&](uint64_t index,rs_scaffold_nni_endpoint& view) noexcept {
      return rooted_spr?spr_engine.endpoint(index,view,err):engine.endpoint(index,view,err);
    };
    report.cancelled=report.scaffold.cancelled;
    if(!consume(report.scaffold.work)||!searched)return false;
    const bool initialized=initialize_experiment_selected(source,plan,plan_count,band,primary,
      protection.data(),protection.size(),seed,policy,allowances,budgets,output,report.domain,err,entry,operation);
    if(report.domain.allowances.work_limit){
      const auto actual=report.domain.allowances;
      if(actual.work_limit!=allowances.work_limit||actual.persistence_limit!=allowances.persistence_limit||
         actual.persistence_spent!=allowances.persistence_spent||actual.work_spent<allowances.work_spent||
         actual.work_spent>allowances.work_limit||actual.work_spent-entry>operation)
        return fail(err,errc::overflow,0,"scaffold initializer changed allowances");
      allowances=actual;
    }
    if(!initialized)return false;
    auto& s=*data_;uint64_t best=local::none,best_total=s.verification.score;
    for(uint64_t i=0;i<report.scaffold.retained;++i){
      rs_scaffold_nni_endpoint view{};if(!endpoint(i,view))return false;
      if(view.total<best_total){best=i;best_total=view.total;}
      local::endpoint endpoint{*budgets.controller};uint64_t cost{};bool cancelled{};
      const bool assigned=endpoint.assign({view.words,view.word_count},{view.members,view.member_count},view.total,view.ua,
        remaining(),cost,cancelled,err);
      report.cancelled|=cancelled;if(!consume(cost)||!assigned)return false;
      local::values merged{*budgets.domain};buffer<uint64_t> changed{*budgets.scratch,true};bool outside{};
      local::endpoint_stage_metrics staged{};
      if(!local::stage_endpoint(s.model,source,spec.envelope,endpoint,merged,*budgets.scratch,changed,outside,
          endpoint_control,staged,err))return false;
      if(outside)return fail(err,errc::invalid_graph,spec.envelope,"scaffold result escapes retained envelope");
      if(!changed.empty()){
        uint64_t ports{},contexts{};
        if(!checked_add(report.new_contexts,staged.new_contexts,report.new_contexts)||
           !checked_add(s.progress.retired_ports,staged.retired_ports,ports)||
           !checked_add(s.progress.retired_contexts,staged.retired_contexts,contexts))
          return fail(err,errc::overflow,0,"scaffold definition accounting overflows");
        s.progress.retired_ports=ports;s.progress.retired_contexts=contexts;
        rs_local_domain_access::exchange_values(s.model,merged);
      }
    }
    if(best!=local::none){
      rs_scaffold_nni_endpoint view{};if(!endpoint(best,view))return false;
      local::endpoint endpoint{*budgets.controller};uint64_t cost{};bool cancelled{};
      const bool assigned=endpoint.assign({view.words,view.word_count},{view.members,view.member_count},view.total,view.ua,
        remaining(),cost,cancelled,err);
      report.cancelled|=cancelled;if(!consume(cost)||!assigned)return false;
      auto output_options=output;output_options.memory=budgets.alternate;rs_joint_metrics emitted{};cost=0;
      const bool lifted=rs_local_scaffold_access::materialize(source,spec.envelope,endpoint,s.carriers[1],output_options,
        *budgets.scratch,remaining(),cost,cancelled,emitted,err);
      report.cancelled|=cancelled;if(!consume(cost)||!lifted)return false;
      const bool verified=s.carriers[1].score({remaining().work.max_work},report.winner,err,budgets.scratch);
      if(!consume(report.winner.work)||!verified)return false;
      if(report.winner.score!=view.total||report.winner.ua_score!=view.ua||report.winner.score>=s.verification.score)
        return fail(err,errc::invalid_graph,0,"scaffold lifted winner differs from conditional objective");
      local::values identity{*budgets.domain},rebased{*budgets.domain};local::metrics measured{};
      const bool identified=local::identity_from_carrier(s.model,s.carriers[1],identity,*budgets.scratch,remaining(),measured,err);
      if(!consume(measured.work)||!identified)return false;
      uint64_t ports{},contexts{};measured={};
      const bool refreshed=local::rebase(s.model,identity,rebased,*budgets.scratch,remaining(),measured,ports,contexts,err);
      if(!consume(measured.work)||!refreshed)return false;
      rs_local_domain_access::exchange_values(s.model,rebased);s.active=1;
      if(!checked_add(s.progress.retired_ports,ports,s.progress.retired_ports)||
         !checked_add(s.progress.retired_contexts,contexts,s.progress.retired_contexts))
        return fail(err,errc::overflow,0,"scaffold rebase retirement counters overflow");
      report.adopted=true;
    }
    rs_conditional_chart_builder compiled;rs_conditional_chart_update_metrics compilation{};
    const bool built=control::initialize_local(compiled,s.carrier(),s.model,*budgets.domain,*budgets.scratch,
      remaining(),compilation,err,nullptr);
    if(!consume(compilation.update.work)||!built)return false;
    const bool round=s.carrier().score({remaining().work.max_work},report.round,err,budgets.scratch);
    if(!consume(report.round.work)||!round)return false;
    const auto expected=report.adopted?report.winner.score:s.verification.score;
    const auto expected_ua=report.adopted?report.winner.ua_score:s.verification.ua_score;
    if(report.round.score!=expected||report.round.ua_score!=expected_ua)
      return fail(err,errc::invalid_graph,0,"scaffold round whole verification differs");
    const bool final=s.carrier().score({remaining().work.max_work},report.final,err,budgets.scratch);
    if(!consume(report.final.work)||!final)return false;
    if(report.final.score!=expected||report.final.ua_score!=expected_ua)
      return fail(err,errc::invalid_graph,0,"scaffold final whole verification differs");
    if(s.active){s.carriers[0].~rs_fold();::new(static_cast<void*>(&s.carriers[0])) rs_fold{};}
    const rs_fold* roots[]{&s.carrier()};buffer<local::backing_record> owners{*budgets.scratch,true};
    uint64_t inventory{};bool inventory_cancelled{};
    const bool observed=rs_locus_trajectory_detail::access::observe_backings(roots,1,*budgets.scratch,owners,
      remaining(),inventory,inventory_cancelled,err);
    report.cancelled|=inventory_cancelled;if(!consume(inventory)||!observed)return false;
    s.progress.whole_backings=0;
    for(const auto& backing:owners)s.progress.whole_backings+=uint64_t(backing.topology_bearing);
    if(report.cancelled||limits.cancellation.stop_requested())
      return fail(err,errc::resource_limit,0,"scaffold cancelled before publication");
    uint64_t control_work{};bool cancelled{};auto tail=remaining();local::meter terminal{tail,control_work,cancelled,err};
    if(!terminal.take(2)||!consume(control_work))return false;
    s.refinement.acquisition_trials=report.scaffold.candidates;budgets.controller->note_copy(sizeof(uint64_t));
    control::exchange(s.language,compiled);s.verification=report.final;s.progress.published=true;return true;
  }();
  report.cancelled|=limits.cancellation.stop_requested();
  if(report.cancelled&&err.code==errc::none)
    fail(err,errc::resource_limit,0,"scaffold cancelled before publication");
  if(data_)allowances.work_spent=data_->cursor.acquisition.spent;
  report.work=allowances.work_spent-entry;report.domain.allowances=allowances;
  report.domain.cancelled=report.cancelled;
  for(unsigned i=0;i<8;++i){const auto now=roles[i]->tracked_copy_bytes();
    if(now<before[i]||!checked_add(report.copy_bytes,now-before[i],report.copy_bytes)){
      fail(err,errc::overflow,0,"scaffold copies overflow");if(data_)reset();report.adopted=false;return false;}}
  if(!done||report.cancelled){if(data_)reset();report.domain.ready=report.domain.retained=report.domain.published=false;
    report.adopted=false;report.domain.stop_error=err;report.domain.outcome=rs_local_spr_outcome::unavailable;return false;}
  data_->progress.copy_bytes=report.copy_bytes;rs_local_domain_access::refresh(*data_);
  report.domain=data_->progress;report.domain.work=report.work;report.domain.cancelled=report.cancelled;
  report.published=true;return true;
}
} // namespace ogi_phylo
