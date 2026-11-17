#include <ogi_phylo/rs_local_rich_sweep.hpp>
#include <ogi_phylo/rs_local_ordinary_enrichment.hpp>
#include "rs_local_contributor_domain_internal.hpp"
#include "rs_local_experiment_internal.hpp"
#include "rs_local_optimal_pool_internal.hpp"
#include "rs_local_seam_factor_internal.hpp"

namespace ogi_phylo {
namespace {
namespace local=rs_local_contributor_detail;
namespace conditional=rs_conditional_chart_detail;
uint64_t minimum(uint64_t a,uint64_t b) noexcept{return a<b?a:b;}
bool add(uint64_t& total,uint64_t amount,error& err) noexcept {
  return checked_add(total,amount,total)||fail(err,errc::overflow,0,"rich sweep counter overflows");
}
struct phase_timer {
  uint64_t& value;uint64_t started{clock_ns()};
  ~phase_timer(){const auto elapsed=clock_ns()-started;value=elapsed>__UINT64_MAX__-value?__UINT64_MAX__:value+elapsed;}
};
}
rs_scaffold_outcome rs_local_domain::sweep_one_away(rs_local_query_basis expected,rs_local_rich_sweep_limits requested,
    rs_local_rich_sweep_metrics& report,error& err,ogi::stop_token caller) noexcept {
  report={};err={};
  if(!data_||!generation_){fail(err,errc::invalid_graph,0,"rich sweep needs a ready owner");return rs_scaffold_outcome::unavailable;}
  auto& s=*data_;
  const auto expose=[&]() noexcept {rs_local_domain_access::refresh(s);report.domain=s.progress;
    report.score=s.verification.score;report.ua=s.verification.ua_score;report.retained=s.verification.completed;};
  expose();
  if(expected.owner!=this||expected.generation!=generation_||!expected.revision||expected.revision!=s.model.revision){
    report.stale=true;fail(err,errc::invalid_graph,expected.revision,"rich sweep basis is stale");return rs_scaffold_outcome::unavailable;
  }
  report.input_generation=expected.generation;report.input_revision=expected.revision;
  report.pool_per_port=requested.optimal_pools?requested.pool.retain_per_port:requested.pool_per_port;
  report.optimal_pool_mode=requested.optimal_pools;
  if(s.prepared||!s.verification.completed||!s.refinement.trials_known||(!requested.optimal_pools&&!requested.pool_per_port)||
     !requested.max_sweeps||!requested.max_candidates||!requested.kernel.work.max_work||
     !requested.kernel.tile_classes||requested.kernel.tile_classes>64||!requested.kernel.max_classes||
     (requested.optimal_pools&&(!requested.pool.max_words_per_port||!requested.pool.retain_per_port||!requested.pool.max_displays))){
    fail(err,errc::invalid_graph,0,"rich sweep needs closed ownership, known trials and explicit finite limits");
    return rs_scaffold_outcome::unavailable;
  }
  rs_local_enrichment_metrics retired{};
  if(!discard_ordinary_enrichment(retired,err))return rs_scaffold_outcome::unavailable;
  if(s.budgets.context->current()||s.budgets.local_owner->current()||
     conditional::configuration_access::uses_budget(s.language,s.budgets.scratch)||
     conditional::configuration_access::uses_budget(s.language,s.budgets.local_owner)){
    fail(err,errc::invalid_graph,0,"rich sweep requires private empty numerical roles");return rs_scaffold_outcome::unavailable;
  }
  auto kernel=requested.kernel;
  kernel.work.max_work=minimum(kernel.work.max_work,minimum(s.model.limits.kernel.work.max_work,s.cursor.policy.search.local.kernel.work.max_work));
  kernel.max_classes=minimum(kernel.max_classes,minimum(s.model.limits.kernel.max_classes,s.cursor.policy.search.local.kernel.max_classes));
  kernel.tile_classes=minimum(kernel.tile_classes,minimum(s.model.limits.kernel.tile_classes,s.cursor.policy.search.local.kernel.tile_classes));
  report.ports=s.model.ports.size();report.classes=s.model.classes;report.sites=s.model.sites;report.logical_leaves=s.model.leaves;
  report.before_total=s.verification.score;report.before_ua=s.verification.ua_score;
  if(report.classes>kernel.max_classes){fail(err,errc::resource_limit,report.classes,"rich sweep class ceiling is incomplete");return rs_scaffold_outcome::unavailable;}
  rs_local_trial_accounting trials{};if(!inspect_trials(trials,err))return rs_scaffold_outcome::unavailable;
  const auto candidate_limit=minimum(requested.max_candidates,trials.joint_trials<=trials.joint_ceiling?trials.joint_ceiling-trials.joint_trials:0);
  const auto entry=s.cursor.acquisition.spent;
  const auto operation=s.cursor.remaining(local::work_role::acquisition,kernel.work.max_work);
  // One noncancellable store journals completed objectives, including a last
  // full reduction followed by cancellation. It is reserved, not prepaid.
  constexpr uint64_t terminal=1;
  if(operation<=terminal||!candidate_limit||(requested.optimal_pools&&candidate_limit<2)){report.stop=candidate_limit&&operation<=terminal?
    rs_local_rich_sweep_stop::work_limit:rs_local_rich_sweep_stop::candidate_limit;
    fail(err,errc::resource_limit,0,"rich sweep lacks objective/control allowance");return rs_scaffold_outcome::retained_incomplete;}
  ogi::stop_source linked;const auto stop=[&]() noexcept{(void)linked.request_stop();};
  ogi::stop_callback explicit_stop{caller,stop},policy_stop{requested.kernel.cancellation,stop};kernel.cancellation=linked.get_token();
  memory_budget* providers[]{s.budgets.controller,s.budgets.domain,s.budgets.observations,s.budgets.context,
    s.budgets.local_owner,s.budgets.scratch,s.budgets.primary,s.budgets.alternate};
  uint64_t before_copy[8]{};for(unsigned i=0;i<8;++i)before_copy[i]=providers[i]->tracked_copy_bytes();
  report.attempted=true;
  const auto remaining=[&]() noexcept {auto out=kernel;const auto used=s.cursor.acquisition.spent-entry;
    out.work.max_work=used<=operation&&terminal<=operation-used?operation-used-terminal:0;return out;};
  const auto absorb=[&](uint64_t cost,uint64_t& phase,bool cancelled=false) noexcept {
    report.cancelled|=cancelled;const auto used=s.cursor.acquisition.spent-entry;
    if(used>operation||terminal>operation-used||cost>operation-used-terminal)
      return fail(err,errc::overflow,cost,"rich sweep phase exceeded its WORK allowance");
    return s.cursor.absorb(local::work_role::acquisition,cost,err)&&add(phase,cost,err);
  };
  const auto take=[&](uint64_t count=1) noexcept {uint64_t paid{};bool cancelled{};local::meter work{remaining(),paid,cancelled,err};
    const bool okay=work.take(count);return absorb(paid,report.control_work,cancelled)&&okay;};
  buffer<uint64_t> selectors{*s.budgets.controller,true},pools{*s.budgets.controller,true};
  buffer<uint64_t> trial_selectors{*s.budgets.controller,true},best_selectors{*s.budgets.controller,true};
  local::optimal_display_pools optimal{*s.budgets.controller};
  buffer<rs_conditional_chart_choice> word{*s.budgets.scratch,true},trial_word{*s.budgets.scratch,true};
  uint64_t upper=s.verification.score,upper_ua=s.verification.ua_score;
  bool limited{},closed{};
  const bool searched=[&]() noexcept {
    bool seeded{};
    {phase_timer elapsed{report.verification_ns};
      seeded=s.carrier().score({remaining().work.max_work},report.seed,err,s.budgets.scratch);}
    if(!absorb(report.seed.work,report.verification_work)||!seeded||!take(0))return false;
    if(report.seed.score!=upper||report.seed.ua_score!=upper_ua)
      return fail(err,errc::invalid_graph,0,"rich sweep fresh seed differs from its carrier");
    conditional::builder_view view{};
    if(!conditional::configuration_access::view(s.language,view,err)||!selectors.resize(size_t(report.ports),err)||
       !pools.resize(size_t(report.ports),err))return false;
    if(requested.optimal_pools){
      auto policy=requested.pool;policy.max_displays=minimum(policy.max_displays,candidate_limit-1);
      bool built{};
      {phase_timer elapsed{report.prepare_ns};built=local::build_optimal_display_pools(s.model,s.carrier(),optimal,*s.budgets.scratch,
        remaining(),policy,report.pools,err);}
      if(!absorb(report.pools.work,report.prepare_work,report.pools.cancelled)||!built)return false;
      if(optimal.ports.size()!=report.ports||report.pools.displays_scored>=candidate_limit)
        return fail(err,errc::invalid_graph,0,"optimal pool objective or port domain differs");
      if(!trial_selectors.resize(size_t(report.ports),err)||!best_selectors.resize(size_t(report.ports),err))return false;
    }
    for(uint64_t p=0;p<report.ports;++p){
      if(!take())return false;
      rs_conditional_port_metrics info{};if(!conditional::port(*view.model,p,info,err))return false;
      const bool grammar_root=p==0&&local::has_whole_envelope(s.model);
      pools[size_t(p)]=grammar_root?0:requested.optimal_pools?optimal.ports[size_t(p)].members.count:minimum(info.local_selectors,requested.pool_per_port);
      if(!pools[size_t(p)]&&!grammar_root)
        return fail(err,errc::invalid_graph,p,"rich sweep port has no coherent pool member");
      if(requested.optimal_pools){const auto& pool=optimal.ports[size_t(p)];
        if(pools[size_t(p)]&&(!pool.optimal||pool.diversity_capped))++report.pool_truncated_ports;
      }else if(!grammar_root&&pools[size_t(p)]<info.local_selectors)++report.pool_truncated_ports;
      if(!add(report.pool_choices,pools[size_t(p)],err))return false;
      s.budgets.controller->note_copy(2*sizeof(uint64_t));
    }
    report.pools_truncated=report.pool_truncated_ports!=0;
    conditional::coherent_query numerical{*s.budgets.local_owner,*s.budgets.scratch};
    conditional::coherent_query_metrics prepared{};
    bool ready{};
    {phase_timer elapsed{report.prepare_ns};ready=numerical.initialize(s.language,remaining(),prepared,err);}
    report.compact=prepared.compact;
    if(!absorb(prepared.work,report.prepare_work,prepared.cancelled)||!ready)return false;
    const auto canonical=[&](buffer<rs_conditional_chart_choice>& out,const buffer<uint64_t>& choices) noexcept {
      phase_timer elapsed{report.selection_ns};
      conditional::coherent_query_metrics measured{};
      const bool okay=numerical.canonical(choices.data(),choices.size(),out,remaining(),measured,err);
      return absorb(measured.work,report.selection_work,measured.cancelled)&&okay;
    };
    const auto normalize_inactive=[&]() noexcept {
      phase_timer elapsed{report.selection_ns};
      size_t next{};
      for(size_t p=0;p<selectors.size();++p){
        if(!take())return false;
        if(next<word.size()&&word[next].port==p){++next;continue;}
        if(selectors[p]){selectors[p]=0;s.budgets.controller->note_copy(sizeof(uint64_t));}
      }
      return true;
    };
    const auto score=[&](const buffer<rs_conditional_chart_choice>& selected,uint64_t& total) noexcept {
      phase_timer elapsed{report.score_ns};
      conditional::coherent_query_metrics measured{};
      const bool okay=numerical.score(selected.data(),selected.size(),remaining(),measured,err);
      report.compact=measured.compact;
      const bool charged=absorb(measured.work,report.score_work,measured.cancelled);
      // Full all-pattern reductions are paid even if the final publication
      // boundary notices cancellation. Partial pattern tails are not trials.
      if(measured.classes_completed==report.classes&&!add(report.candidates_scored,1,err))return false;
      if(!charged||!okay)return false;
      total=measured.total;return true;
    };
    uint64_t identity{};
    if(!canonical(word,selectors)||!score(word,identity))return false;
    if(identity!=upper)return fail(err,errc::invalid_graph,0,"rich sweep cash-carrying identity differs");
    report.prepared=true;
    for(uint64_t sweep=0;sweep<requested.max_sweeps;++sweep){
      if(!take()||!add(report.sweeps_attempted,1,err))return false;
      bool changed{};
      for(uint64_t p=0;p<report.ports;++p){
        if(!take())return false;
        if(p==0&&local::has_whole_envelope(s.model))continue;
        bool reached{};for(const auto& active:word){if(!take())return false;if(active.port==p)reached=true;}
        if(!reached)continue;
        if(!add(report.port_visits,1,err))return false;
        if(requested.optimal_pools){
          const auto copy_choices=[&](buffer<uint64_t>& to,const buffer<uint64_t>& from) noexcept {
            if(to.size()!=from.size())return fail(err,errc::invalid_graph,p,"pool selector dimensions differ");
            for(size_t i=0;i<from.size();++i){if(!take())return false;to[i]=from[i];
              s.budgets.controller->note_copy(sizeof(uint64_t));}
            return true;
          };
          if(!copy_choices(best_selectors,selectors))return false;
          auto best_total=upper,best_ua=upper_ua;bool found{};
          const auto install=[&]() noexcept {
            if(found){if(!copy_choices(selectors,best_selectors)||!add(report.improvements,1,err))return false;
              upper=best_total;upper_ua=best_ua;changed=true;}
            return canonical(word,selectors)&&normalize_inactive();
          };
          for(uint64_t option=0;option<pools[size_t(p)];++option){
            if(!copy_choices(trial_selectors,selectors))return false;
            local::metrics applied{};const auto member=optimal.ports[size_t(p)].members.first+option;
            const bool selected=local::apply_optimal_pool_member(s.model,optimal,p,member,trial_selectors,remaining(),applied,err);
            s.budgets.controller->note_copy(applied.copy_bytes);
            if(!absorb(applied.work,report.selection_work,applied.cancelled)||!selected||
               !canonical(trial_word,trial_selectors))return false;
            bool same=trial_word.size()==word.size();
            if(same)for(size_t i=0;i<word.size();++i){if(!take(4))return false;
              const auto& a=word[i];const auto& b=trial_word[i];
              if(a.port!=b.port||a.partition!=b.partition||a.left!=b.left||a.right!=b.right){same=false;break;}}
            if(same)continue;
            if(report.candidates_scored>=candidate_limit-report.pools.displays_scored){
              if(!install())return false;
              report.stop=rs_local_rich_sweep_stop::candidate_limit;limited=true;return true;
            }
            uint64_t total{};if(!score(trial_word,total))return false;
            if(total>=best_total)continue;
            if(!add(report.strict_candidates,1,err))return false;
            const auto target=1-s.active;auto* output_memory=target?s.budgets.alternate:s.budgets.primary;
            const auto baseline=output_memory->current();rs_conditional_chart_query_metrics verified{};bool valid{},charged{};
            {
              phase_timer elapsed{report.verification_ns};rs_fold temporary;auto output=s.output;output.memory=output_memory;
              valid=s.language.display(trial_word.data(),trial_word.size(),temporary,output,*s.budgets.scratch,remaining(),verified,err);
              charged=absorb(verified.work,report.verification_work,verified.cancelled);
            }
            if(output_memory->current()!=baseline)return fail(err,errc::invalid_graph,p,"pool temporary output baseline differs");
            if(!charged||!valid)return false;
            if(!verified.verified||verified.total!=total)
              return fail(err,errc::invalid_graph,p,"pool tuple and independent whole TOTAL differ");
            if(!add(report.strict_verified,1,err)||!copy_choices(best_selectors,trial_selectors))return false;
            best_total=verified.total;best_ua=verified.ua;found=true;
          }
          if(!install())return false;
          continue;
        }
        const auto original=selectors[size_t(p)];auto best=original;auto best_total=upper,best_ua=upper_ua;
        for(uint64_t option=0;option<pools[size_t(p)];++option){
          if(option==original)continue;
          if(report.candidates_scored>=candidate_limit-report.pools.displays_scored){selectors[size_t(p)]=best;
            if(best!=original){upper=best_total;upper_ua=best_ua;if(!add(report.improvements,1,err))return false;}
            if(!canonical(word,selectors)||!normalize_inactive())return false;
            report.stop=rs_local_rich_sweep_stop::candidate_limit;limited=true;return true;
          }
          selectors[size_t(p)]=option;
          if(!canonical(trial_word,selectors))return false;
          uint64_t total{};if(!score(trial_word,total))return false;
          if(total>=best_total)continue;
          if(!add(report.strict_candidates,1,err))return false;
          const auto target=1-s.active;auto* output_memory=target?s.budgets.alternate:s.budgets.primary;
          const auto baseline=output_memory->current();rs_conditional_chart_query_metrics verified{};bool valid{},charged{};
          {
            phase_timer elapsed{report.verification_ns};
            rs_fold temporary;auto output=s.output;output.memory=output_memory;
            valid=s.language.display(trial_word.data(),trial_word.size(),temporary,output,*s.budgets.scratch,remaining(),verified,err);
            charged=absorb(verified.work,report.verification_work,verified.cancelled);
          }
          if(output_memory->current()!=baseline)return fail(err,errc::invalid_graph,p,"rich sweep strict temporary output baseline differs");
          if(!charged||!valid)return false;
          if(!verified.verified||verified.total!=total)
            return fail(err,errc::invalid_graph,p,"rich sweep provisional and independent whole TOTAL differ");
          if(!add(report.strict_verified,1,err))return false;
          best=option;best_total=verified.total;best_ua=verified.ua;
        }
        selectors[size_t(p)]=best;
        if(best!=original){upper=best_total;upper_ua=best_ua;changed=true;if(!add(report.improvements,1,err))return false;}
        if(!canonical(word,selectors)||!normalize_inactive())return false;
      }
      if(!add(report.sweeps_completed,1,err))return false;
      if(!changed){closed=true;report.stop=rs_local_rich_sweep_stop::one_away_optimal;return true;}
    }
    report.stop=rs_local_rich_sweep_stop::sweep_limit;limited=true;return true;
  }();
  // Numerical projection owners have retired. Retire the frozen pool response
  // rows and private selector banks too; only the complete chosen word is
  // needed by the following owned whole transaction.
  selectors=buffer<uint64_t>{*s.budgets.controller,true};pools=buffer<uint64_t>{*s.budgets.controller,true};
  trial_selectors=buffer<uint64_t>{*s.budgets.controller,true};
  best_selectors=buffer<uint64_t>{*s.budgets.controller,true};
  optimal.~optimal_display_pools();::new(static_cast<void*>(&optimal)) local::optimal_display_pools{*s.budgets.controller};
  trial_word=buffer<rs_conditional_chart_choice>{*s.budgets.scratch,true};
  uint64_t objectives{},trial_total{};const bool counted=checked_add(report.candidates_scored,report.pools.displays_scored,objectives)&&
    objectives<=candidate_limit&&checked_add(s.refinement.acquisition_trials,objectives,trial_total);
  if(!counted){fail(err,errc::overflow,0,"rich sweep objective journal exceeds its held ceiling");closed=limited=false;}
  const bool journaled=s.cursor.absorb(local::work_role::acquisition,terminal,err);
  if(journaled){++report.control_work;
    if(counted){s.refinement.acquisition_trials=trial_total;s.budgets.controller->note_copy(sizeof(uint64_t));}}
  else closed=limited=false;
  report.cancelled|=linked.stop_requested();
  if(searched&&counted&&journaled&&!report.cancelled){
    auto policy=rs_chart_session_limits{};policy.family=s.model.limits;
    const auto used=s.cursor.acquisition.spent-entry;
    policy.family.kernel=kernel;policy.family.kernel.work.max_work=used<=operation?operation-used:0;
    // This word path performs no exact-chart DFS. Preserve any existing query
    // policy rather than installing zero prefix/witness ceilings for later use.
    if(s.queries.bound){policy.max_prefixes=s.queries.policy.max_prefixes;
      policy.max_extra_witnesses=s.queries.policy.max_extra_witnesses;}
    rs_scaffold_outcome result{};
    {phase_timer elapsed{report.adoption_ns};
      result=query_selected_word(expected,policy,word.data(),word.size(),upper,upper_ua,report.adoption,err,linked.get_token());}
    report.adoption_work=report.adoption.work;report.cancelled|=report.adoption.cancelled;
    if(result!=rs_scaffold_outcome::unavailable){report.adopted=report.adoption.adopted;
      report.completed=report.one_away_optimal=closed;
    }else {report.adoption_unsupported=err.code==errc::unsupported;closed=limited=false;}
  }else {closed=limited=false;}
  if(report.cancelled)report.stop=rs_local_rich_sweep_stop::cancelled;
  else if(!searched||(!closed&&!limited))report.stop=err.code==errc::resource_limit?
    rs_local_rich_sweep_stop::work_limit:rs_local_rich_sweep_stop::invalid;
  report.work=s.cursor.acquisition.spent-entry;
  word=buffer<rs_conditional_chart_choice>{*s.budgets.scratch,true};
  // The nested query's separate temporary provider is outside the eight
  // existing owner roles; include it once, including a failed display prefix.
  report.copy_bytes=report.adoption.secondary.copy_bytes;
  for(unsigned i=0;i<8;++i){const auto now=providers[i]->tracked_copy_bytes();
    if(now<before_copy[i]||!add(report.copy_bytes,now-before_copy[i],err))return rs_scaffold_outcome::unavailable;}
  expose();
  if(closed)return rs_scaffold_outcome::complete;
  if(limited||report.cancelled||err.code==errc::resource_limit){
    if(report.retained)return rs_scaffold_outcome::retained_incomplete;
  }
  return rs_scaffold_outcome::unavailable;
}
} // namespace ogi_phylo
