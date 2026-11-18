#include "rs_local_contributor_stage.hpp"
#include "rs_local_contributor_ownership.hpp"
#include "rs_local_endpoint_stage_internal.hpp"
namespace ogi_phylo {
namespace {namespace local=rs_local_contributor_detail;
using control=rs_conditional_chart_detail::configuration_access;
bool add(uint64_t& total,uint64_t amount,error& err) noexcept {
  return checked_add(total,amount,total)||fail(err,errc::overflow,0,"local stage counter overflows");
}}
bool rs_local_domain_access::prepare_contributions(rs_local_domain::state& s,rs_local_spr& problem,uint64_t cut,
    const local::collection& endpoints,uint64_t final_reserve,uint64_t terminal,const local::refinement_call_budget* call,
    local::contribution_stage& stage,error& err,ogi::stop_token cancellation) noexcept {
  using phase=rs_local_attempt_phase;
  if(endpoints.count()>16)return fail(err,errc::invalid_graph,endpoints.count(),"local stage endpoint bound is invalid");
  const auto at=[&](phase p) noexcept {if(!call||call->acquisition_attempt){s.progress.attempt.phase=p;s.progress.attempt.phase_completed=false;}};
  const auto completed=[&]() noexcept {if(!call||call->acquisition_attempt)s.progress.attempt.phase_completed=true;};
  const auto limits_for=[&](uint64_t reserve=0) noexcept {
    auto limits=s.cursor.policy.search.local.kernel;limits.cancellation=cancellation;
    if(limits.work.max_work>s.model.limits.kernel.work.max_work)limits.work=s.model.limits.kernel.work;
    if(limits.max_classes>s.model.limits.kernel.max_classes)limits.max_classes=s.model.limits.kernel.max_classes;
    if(limits.tile_classes>s.model.limits.kernel.tile_classes)limits.tile_classes=s.model.limits.kernel.tile_classes;
    limits.work.max_work=s.cursor.remaining(local::work_role::acquisition,limits.work.max_work);
    if(call){const auto spent=s.cursor.acquisition.spent-call->entry_spent;
      if(limits.max_classes>call->max_classes)limits.max_classes=call->max_classes;
      if(limits.tile_classes>call->tile_classes)limits.tile_classes=call->tile_classes;
      const auto left=spent<=call->operation_limit?call->operation_limit-spent:0;
      if(limits.work.max_work>left)limits.work.max_work=left;}
    if(!checked_add(reserve,terminal,reserve)){limits.work.max_work=0;return limits;}
    limits.work.max_work=reserve<=limits.work.max_work?limits.work.max_work-reserve:0;return limits;
  };
  const auto absorb=[&](uint64_t amount) noexcept {
    if(call){const auto spent=s.cursor.acquisition.spent-call->entry_spent;
      if(spent>call->operation_limit||amount>call->operation_limit-spent)
        return fail(err,errc::overflow,spent,"local stage exceeded TOTAL call WORK");}
    return s.cursor.absorb(local::work_role::acquisition,amount,err);
  };
  const auto take=[&](uint64_t amount=1,uint64_t reserve=0) noexcept {
    uint64_t charged{};bool stopped{};auto limits=limits_for(reserve);local::meter work{limits,charged,stopped,err};
    const bool ok=work.take(amount);s.progress.cancelled|=stopped;return absorb(charged)&&ok;
  };
  const auto absorb_values=[&](const local::metrics& cost) noexcept {s.progress.cancelled|=cost.cancelled;return absorb(cost.work);};
  const auto score=[&](const rs_fold& source,rs_score_metrics& result,uint64_t reserve=0) noexcept {
    const bool done=source.score({limits_for(reserve).work.max_work},result,err,s.budgets.scratch);
    return absorb(result.work)&&done&&(!call||take(0,reserve));
  };
  uint64_t round_reserve{};
  if(!checked_mul(final_reserve,3,round_reserve))return fail(err,errc::overflow,0,"local stage gate reserve overflows");
  struct endpoint_control_context {
    const decltype(limits_for)& get_limits;
    const decltype(absorb)& charge;
    const decltype(at)& begin_phase;
    const decltype(completed)& finish_phase;
    bool& cancelled;uint64_t reserve;
  } endpoint_context{limits_for,absorb,at,completed,s.progress.cancelled,round_reserve};
  const local::endpoint_stage_control endpoint_control{&endpoint_context,
    [](void* context) noexcept {
      const auto& binding=*static_cast<endpoint_control_context*>(context);
      return binding.get_limits(binding.reserve);
    },[](void* context,uint64_t work,bool cancelled) noexcept {
      auto& binding=*static_cast<endpoint_control_context*>(context);binding.cancelled|=cancelled;
      return binding.charge(work);
    },[](void* context,local::endpoint_stage_phase current,bool done) noexcept {
      auto& binding=*static_cast<endpoint_control_context*>(context);
      if(done){
        // This caller's merge phase also includes its changed-part coverage
        // bookkeeping below; retain the old completion boundary on failure.
        if(current!=local::endpoint_stage_phase::merge)binding.finish_phase();
        return;
      }
      switch(current){
        case local::endpoint_stage_phase::endpoint_binding:binding.begin_phase(phase::endpoint_binding);break;
        case local::endpoint_stage_phase::projection:binding.begin_phase(phase::projection);break;
        case local::endpoint_stage_phase::merge:binding.begin_phase(phase::merge);break;
      }
    }};
      completed();at(phase::model_copy);
      auto& staged_model=stage.model;local::metrics copied{};
      const bool cloned=local::copy(staged_model,s.model,limits_for(round_reserve),copied,err);
      if(!absorb_values(copied)||!cloned)return false;
      completed();
      auto& changed_keys=stage.changed_keys;
      auto& admitted_contexts=stage.new_contexts;auto& any_change=stage.changed;auto& outside_changed=stage.outside_changed;
      for(uint64_t n=0;n<endpoints.count();++n){
        at(phase::endpoint_binding);
        const auto* endpoint=endpoints.at(n,err);if(!endpoint)return false;
        local::values updated{*s.budgets.domain};buffer<uint64_t> changed{*s.budgets.scratch,true};bool outside{};
        local::endpoint_stage_metrics staged{};
        uint64_t capture=local::none;
        if(stage.capture_root!=local::none){
          if(stage.capture_root>=s.model.ports.size())return fail(err,errc::invalid_graph,stage.capture_root,"local capture root is outside input PLAN");
          const auto original=s.model.ports[size_t(stage.capture_root)].members;
          for(size_t p=0;p<staged_model.ports.size();++p){const auto set=staged_model.ports[p].members;
            if(!take(1,round_reserve))return false;
            if(set.count!=original.count)continue;
            bool same=true;for(uint64_t i=0;i<set.count;++i){if(!take(1,round_reserve))return false;
              if(staged_model.members[size_t(set.first+i)]!=s.model.members[size_t(original.first+i)]){same=false;break;}}
            if(same){capture=p;break;}
          }
          if(capture==local::none)return fail(err,errc::unsupported,stage.capture_root,"local capture root disappeared");
        }
        const local::endpoint_stage_selection selection{capture,&stage.words[n],s.budgets.controller};
        if(!local::stage_endpoint(staged_model,s.carrier(),cut,*endpoint,updated,*s.budgets.scratch,
            changed,outside,endpoint_control,staged,err,selection))return false;
        outside_changed|=outside;
        if(!changed.empty()){
          if(!add(admitted_contexts,staged.new_contexts,err)||!add(stage.retired_ports,staged.retired_ports,err)||
             !add(stage.retired_contexts,staged.retired_contexts,err))return false;
          if(capture!=local::none)for(uint64_t i=0;i<n;++i){
            local::metrics rebound{};buffer<rs_conditional_chart_choice> word{*s.budgets.controller,true};
            const bool kept=local::rebind_selected_word(staged_model,capture,{stage.words[i].data(),stage.words[i].size()},updated,
              word,*s.budgets.controller,*s.budgets.scratch,limits_for(round_reserve),rebound,err);
            if(!absorb_values(rebound)||!kept)return false;
            stage.words[i]=static_cast<buffer<rs_conditional_chart_choice>&&>(word);
          }
          for(const auto p:changed){
            if(p>=staged_model.ports.size())return fail(err,errc::invalid_graph,p,"local changed part escapes input PLAN");
            const auto set=staged_model.ports[size_t(p)].members;uint64_t original=local::none;
            for(size_t q=0;q<s.model.ports.size();++q){const auto old=s.model.ports[q].members;
              if(!take(1,round_reserve))return false;
              if(set.count!=old.count)continue;
              bool same=true;for(uint64_t i=0;i<set.count;++i){if(!take(1,round_reserve))return false;
                if(staged_model.members[size_t(set.first+i)]!=s.model.members[size_t(old.first+i)]){same=false;break;}}
              if(same){original=q;break;}
            }
            if(original==local::none)return fail(err,errc::invalid_graph,p,"local changed membership has no original key");
            bool seen{};for(const auto old:changed_keys){if(!take(1,round_reserve))return false;if(old==original){seen=true;break;}}
            if(!seen){if(!take(1,round_reserve)||!changed_keys.push(original,err))return false;s.budgets.scratch->note_copy(sizeof(uint64_t));}
          }
          rs_local_domain_access::exchange_values(staged_model,updated);any_change=true;
        }
        completed();
      }
      auto& adopted=stage.adopted;adopted=endpoints.best_index()!=local::none;
      auto& retired_ports=stage.retired_ports;auto& retired_contexts=stage.retired_contexts;
      const auto target=1-s.active;stage.target=target;auto& round_verified=stage.round;
      if(adopted){
        at(phase::materialization);
        const auto* best=endpoints.at(endpoints.best_index(),err);if(!best)return false;
        if(best->contextual_total>=s.verification.score)return fail(err,errc::invalid_graph,0,"local structural best is not a strict current improvement");
        auto output=s.output;output.memory=target?s.budgets.alternate:s.budgets.primary;
        rs_joint_metrics emission{};uint64_t emitted{};bool stopped{};
        const bool materialized=rs_locus_trajectory_detail::access::materialize_structural(problem,*best,s.carriers[target],output,
          limits_for(round_reserve),emission,emitted,stopped,err);
        s.progress.cancelled|=stopped;if(!absorb(emitted)||!materialized)return false;
        completed();at(phase::winner_verification);
        if(!score(s.carriers[target],round_verified,2*final_reserve))return false;
        if(round_verified.score!=best->contextual_total||round_verified.ua_score!=best->contextual_ua)
          return fail(err,errc::invalid_graph,0,"local winner fresh whole TOTAL/UA differs from exact context");
        if(call&&!call->acquisition_attempt){stage.winner=round_verified;s.budgets.controller->note_copy(sizeof(rs_score_metrics));}
        completed();at(phase::endpoint_binding);
        local::splice replacement{*s.budgets.scratch};uint64_t setup{};
        const bool spliced=replacement.initialize(s.carrier(),cut,*best,limits_for(2*final_reserve),setup,stopped,err);
        s.progress.cancelled|=stopped;if(!absorb(setup)||!spliced)return false;
        completed();at(phase::projection);
        local::values identity{*s.budgets.domain},rebased{*s.budgets.domain};local::metrics projected{},rebuilt{};
        const bool normalized=local::project(staged_model,replacement,identity,*s.budgets.scratch,limits_for(2*final_reserve),projected,err);
        if(!absorb_values(projected)||!normalized)return false;
        completed();at(phase::rebase);
        uint64_t ports{},contexts{};
        const bool refreshed=local::rebase(staged_model,identity,rebased,*s.budgets.scratch,limits_for(2*final_reserve),rebuilt,
          ports,contexts,err);
        if(!absorb_values(rebuilt)||!refreshed||!add(retired_ports,ports,err)||!add(retired_contexts,contexts,err))return false;
        if(stage.capture_root!=local::none)for(uint64_t i=0;i<endpoints.count();++i){
          if(stage.words[i].empty())return fail(err,errc::invalid_graph,i,"local captured word is empty before rebase");
          local::metrics rebound{};buffer<rs_conditional_chart_choice> word{*s.budgets.controller,true};
          const bool kept=local::rebind_selected_word(staged_model,stage.words[i][0].port,
            {stage.words[i].data(),stage.words[i].size()},rebased,word,*s.budgets.controller,*s.budgets.scratch,
            limits_for(2*final_reserve),rebound,err);
          if(!absorb_values(rebound)||!kept)return false;
          stage.words[i]=static_cast<buffer<rs_conditional_chart_choice>&&>(word);
        }
        rs_local_domain_access::exchange_values(staged_model,rebased);any_change=true;

        completed();
      }
      auto& candidate=stage.language;
      if(any_change){rs_conditional_chart_update_metrics compiled{};
        at(phase::compile);
        const bool prepared=control::initialize_local(candidate,adopted?s.carriers[target]:s.carrier(),staged_model,
          *s.budgets.domain,*s.budgets.scratch,limits_for(2*final_reserve),compiled,err,&s.language);
        if(!absorb(compiled.update.work)||!prepared)return false;
        completed();}
      // Round authority is always a fresh full pass, independently of the
      // provisional winner pass above and the advance's final publication.
      at(phase::round_verification);
      if(!score(adopted?s.carriers[target]:s.carrier(),round_verified,final_reserve))return false;
      const auto expected_total=adopted?endpoints.at(endpoints.best_index(),err)->contextual_total:s.verification.score;
      const auto expected_ua=adopted?endpoints.at(endpoints.best_index(),err)->contextual_ua:s.verification.ua_score;
      if(round_verified.score!=expected_total||round_verified.ua_score!=expected_ua)
        return fail(err,errc::invalid_graph,0,"local round fresh whole TOTAL/UA differs");
  return true;
}
bool rs_local_domain_access::verify_boundary(rs_local_domain::state& s,uint64_t final_reserve,uint64_t terminal,
    const local::refinement_call_budget* call,local::contribution_stage& stage,error& err,ogi::stop_token cancellation) noexcept {
  using phase=rs_local_attempt_phase;
  const auto at=[&](phase p) noexcept {if(!call||call->acquisition_attempt){s.progress.attempt.phase=p;s.progress.attempt.phase_completed=false;}};
  const auto completed=[&]() noexcept {if(!call||call->acquisition_attempt)s.progress.attempt.phase_completed=true;};
  const auto limits_for=[&](uint64_t reserve=0) noexcept {
    auto limits=s.cursor.policy.search.local.kernel;limits.cancellation=cancellation;
    if(limits.work.max_work>s.model.limits.kernel.work.max_work)limits.work=s.model.limits.kernel.work;
    if(limits.max_classes>s.model.limits.kernel.max_classes)limits.max_classes=s.model.limits.kernel.max_classes;
    if(limits.tile_classes>s.model.limits.kernel.tile_classes)limits.tile_classes=s.model.limits.kernel.tile_classes;
    limits.work.max_work=s.cursor.remaining(local::work_role::acquisition,limits.work.max_work);
    if(call){const auto spent=s.cursor.acquisition.spent-call->entry_spent;
      if(limits.max_classes>call->max_classes)limits.max_classes=call->max_classes;
      if(limits.tile_classes>call->tile_classes)limits.tile_classes=call->tile_classes;
      const auto left=spent<=call->operation_limit?call->operation_limit-spent:0;
      if(limits.work.max_work>left)limits.work.max_work=left;}
    if(!checked_add(reserve,terminal,reserve)){limits.work.max_work=0;return limits;}
    limits.work.max_work=reserve<=limits.work.max_work?limits.work.max_work-reserve:0;return limits;
  };
  const auto absorb=[&](uint64_t amount) noexcept {
    if(call){const auto spent=s.cursor.acquisition.spent-call->entry_spent;
      if(spent>call->operation_limit||amount>call->operation_limit-spent)
        return fail(err,errc::overflow,spent,"local stage exceeded TOTAL call WORK");}
    return s.cursor.absorb(local::work_role::acquisition,amount,err);
  };
  const auto take=[&](uint64_t amount=1,uint64_t reserve=0) noexcept {
    uint64_t charged{};bool stopped{};auto limits=limits_for(reserve);local::meter work{limits,charged,stopped,err};
    const bool ok=work.take(amount);s.progress.cancelled|=stopped;return absorb(charged)&&ok;
  };
  const auto absorb_values=[&](const local::metrics& cost) noexcept {s.progress.cancelled|=cost.cancelled;return absorb(cost.work);};
  const auto score=[&](const rs_fold& source,rs_score_metrics& result,uint64_t reserve=0) noexcept {
    const bool done=source.score({limits_for(reserve).work.max_work},result,err,s.budgets.scratch);
    return absorb(result.work)&&done&&(!call||take(0,reserve));
  };
  (void)absorb_values;at(phase::inventory);
  const rs_fold* roots[]{stage.adopted?&s.carriers[stage.target]:&s.carrier()};
  buffer<local::backing_record> owners{*s.budgets.scratch,true};uint64_t actual{};bool cancelled{};
  const bool observed=rs_locus_trajectory_detail::access::observe_backings(roots,1,*s.budgets.scratch,owners,
    limits_for(final_reserve),actual,cancelled,err);
  s.progress.cancelled|=cancelled;if(!absorb(actual)||!observed)return false;
  stage.whole_backings=0;for(const auto& owner:owners)stage.whole_backings+=uint64_t(owner.topology_bearing);
  completed();at(phase::final_verification);
  if(!score(*roots[0],stage.final)||stage.final.score!=stage.round.score||stage.final.ua_score!=stage.round.ua_score)
    return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"local completed-boundary final whole check differs");
  return take(0);
}
} // namespace ogi_phylo
