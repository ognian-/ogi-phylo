#include <ogi_phylo/rs_local_induced_optimize.hpp>
#include "rs_local_contributor_domain_internal.hpp"
#include "rs_local_contributor_ownership.hpp"
#include "rs_local_endpoint_stage_internal.hpp"
#include "rs_local_scaffold_materialize.hpp"

namespace ogi_phylo {
namespace {
namespace local=rs_local_contributor_detail;
namespace conditional=rs_conditional_chart_detail;
constexpr uint64_t none=__UINT64_MAX__;
uint64_t minimum(uint64_t a,uint64_t b) noexcept{return a<b?a:b;}
bool add(uint64_t& total,uint64_t amount,error& err) noexcept {
  return checked_add(total,amount,total)||fail(err,errc::overflow,amount,"induced optimizer accounting overflows");
}
void clear_fold(rs_fold& fold) noexcept {fold.~rs_fold();::new(static_cast<void*>(&fold)) rs_fold{};}
bool valid(rs_context_limits k) noexcept {
  return k.work.max_work&&k.work.max_work!=none&&k.max_classes&&k.max_classes!=none&&k.tile_classes&&k.tile_classes<=64;
}
template<class S> struct operation {
  S& state;rs_context_limits kernel;uint64_t entry{},limit{};rs_local_induced_optimize_metrics& report;error& err;
  operation(S& s,rs_context_limits k,rs_local_induced_optimize_metrics& r,error& e) noexcept
    :state{s},kernel{k},entry{s.cursor.acquisition.spent},report{r},err{e}{
    const auto& a=s.model.limits.kernel;const auto& b=s.cursor.policy.search.local.kernel;
    kernel.work.max_work=minimum(kernel.work.max_work,minimum(a.work.max_work,b.work.max_work));
    kernel.max_classes=minimum(kernel.max_classes,minimum(a.max_classes,b.max_classes));
    kernel.tile_classes=minimum(kernel.tile_classes,minimum(a.tile_classes,b.tile_classes));
    limit=s.cursor.remaining(local::work_role::acquisition,kernel.work.max_work);
    const auto& session=s.cursor.session;
    if(session.initialized){const auto used=entry-session.work_entry;
      limit=minimum(limit,session.progress.work_limit-used);}
  }
  rs_context_limits remaining() const noexcept {
    auto result=kernel;const auto used=state.cursor.acquisition.spent-entry;
    result.work.max_work=used<=limit?limit-used:0;return result;
  }
  bool absorb(uint64_t amount,uint64_t& phase,bool cancelled=false) noexcept {
    report.cancelled|=cancelled;
    if(amount>remaining().work.max_work)return fail(err,errc::overflow,amount,"induced optimizer phase exceeded admitted WORK");
    return state.cursor.absorb(local::work_role::acquisition,amount,err)&&add(phase,amount,err);
  }
  bool take(uint64_t& phase,uint64_t amount=1) noexcept {
    uint64_t paid{};bool cancelled{};const auto limits=remaining();local::meter meter{limits,paid,cancelled,err};
    const bool okay=meter.take(amount);return absorb(paid,phase,cancelled)&&okay;
  }
  bool ready() noexcept {
    return take(report.control_work,0)&&(remaining().work.max_work||
      fail(err,errc::resource_limit,limit,"induced optimizer exhausted its admitted WORK"));
  }
  bool measured(const local::metrics& m,uint64_t& phase) noexcept{return absorb(m.work,phase,m.cancelled);}
  bool score(const rs_fold& fold,rs_score_metrics& result) noexcept {
    if(!ready())return false;
    const bool scored=fold.score({remaining().work.max_work},result,err,state.budgets.scratch);
    return absorb(result.work,report.verification_work)&&scored&&take(report.control_work,0);
  }
};
struct copy_observer {
  memory_budget* roles[8]{};uint64_t before[8]{};
  explicit copy_observer(rs_local_domain_budgets b) noexcept {
    memory_budget* selected[]{b.controller,b.domain,b.observations,b.context,b.local_owner,b.scratch,b.primary,b.alternate};
    for(unsigned i=0;i<8;++i){roles[i]=selected[i];before[i]=roles[i]->tracked_copy_bytes();}
  }
  bool total(uint64_t& result,error& err) const noexcept {
    result=0;
    for(unsigned i=0;i<8;++i){const auto now=roles[i]->tracked_copy_bytes();
      if(now<before[i])return fail(err,errc::overflow,i,"induced optimizer copy observation wrapped");
      if(!add(result,now-before[i],err))return false;}
    return true;
  }
};
template<class S,class O> bool bind_part(S& s,uint64_t port,ogi::span<const uint64_t>& members,
    uint64_t& cut,uint64_t& key,O& op) noexcept {
  cut=key=none;
  if(!local::member_view(s.model,s.model.ports[size_t(port)].members,members,op.err))return false;
  if(members.size()<2||members.size()>=s.model.leaves)
    return fail(op.err,errc::unsupported,port,"induced optimizer needs a proper internal part");
  for(uint64_t id=0;id<s.carrier().node_count();++id){
    if(!op.take(op.report.control_work))return false;
    const auto* node=s.carrier().node(id);if(!node||node->clade.count!=members.size())continue;
    auto cursor=s.carrier().begin_clade(id);uint64_t rank{};bool same=true;
    for(const auto member:members){if(!op.take(op.report.control_work))return false;
      if(!s.carrier().next_clade(cursor,rank)||rank!=member){same=false;break;}}
    if(same){if(cut!=none)return fail(op.err,errc::invalid_graph,id,"induced optimizer part clade is ambiguous");cut=id;}
  }
  if(cut==none)return fail(op.err,errc::unsupported,port,"induced optimizer part is not a current clade");
  const auto* node=s.carrier().node(cut);const auto* partition=node&&node->partition_count==1?s.carrier().partition(node->partitions_begin):nullptr;
  if(!partition||partition->slot_count!=2)return fail(op.err,errc::unsupported,cut,"induced optimizer part must be fixed binary");
  for(size_t i=0;i<s.cursor.part_keys.size();++i){
    if(!op.take(op.report.control_work))return false;
    const auto row=s.cursor.part_keys[i];if(row.count!=members.size())continue;
    if(!local::valid_range(row,s.cursor.part_members.size()))return fail(op.err,errc::invalid_graph,i,"induced optimizer epoch key is invalid");
    bool same=true;for(size_t j=0;j<members.size();++j){if(!op.take(op.report.control_work))return false;
      if(s.cursor.part_members[size_t(row.first)+j]!=members[j]){same=false;break;}}
    if(same){if(key!=none)return fail(op.err,errc::invalid_graph,i,"induced optimizer epoch member identity is ambiguous");key=i;}
  }
  return key!=none||fail(op.err,errc::invalid_graph,port,"induced optimizer part has no retained epoch key");
}
// Equal scores alone never establish that a word is the requested whole tree.
template<class S,class O> bool verify_identity(S& s,const local::values& model,
    const rs_conditional_chart_builder& language,const rs_fold& whole,const local::values& identity,
    const rs_score_metrics& expected,O& op) noexcept {
  if(!model.expressions.nodes.empty()){
    // initialize_local bound its designated identity annotations to this
    // exact current carrier before publication. Its immutable carrier pin is
    // a structural identity, while selector zero cannot resolve hidden ORs.
    conditional::builder_view view{};
    if(!op.take(op.report.identity_work)||!conditional::configuration_access::view(language,view,op.err))return false;
    if(!view.model||!conditional::local_model(*view.model)||view.source_count!=1||!view.ordered||
       !view.ordered[0]||!view.ordered[0]->shares_backing(whole))
      return fail(op.err,errc::invalid_graph,0,"induced optimizer current carrier identity differs");
    rs_score_metrics checked{};
    if(!op.score(*view.ordered[0],checked))return false;
    if(!checked.completed||checked.score!=expected.score||checked.ua_score!=expected.ua_score)
      return fail(op.err,errc::invalid_graph,0,"induced optimizer current whole TOTAL/UA differs");
    return op.take(op.report.control_work,0);
  }
  buffer<uint64_t> selectors{*s.budgets.controller,true};
  buffer<rs_conditional_chart_choice> word{*s.budgets.controller,true},proved{*s.budgets.controller,true};
  if(!op.take(op.report.identity_work)||!selectors.resize(model.ports.size(),op.err))return false;
  for(auto& selector:selectors){if(!op.take(op.report.identity_work))return false;
    selector=0;s.budgets.controller->note_copy(sizeof(selector));}
  {
    conditional::coherent_query numerical{*s.budgets.local_owner,*s.budgets.scratch};
    conditional::coherent_query_metrics measured{};
    if(!op.ready())return false;
    const bool initialized=numerical.initialize(language,op.remaining(),measured,op.err);
    if(!op.absorb(measured.work,op.report.identity_work,measured.cancelled)||!initialized)return false;
    measured={};const bool selected=numerical.canonical(selectors.data(),selectors.size(),word,op.remaining(),measured,op.err);
    if(!op.absorb(measured.work,op.report.identity_work,measured.cancelled)||!selected)return false;
  }
  local::metrics rebound{};
  const bool same=local::rebind_selected_word(model,none,{word.data(),word.size()},identity,proved,
    *s.budgets.controller,*s.budgets.scratch,op.remaining(),rebound,op.err);
  if(!op.measured(rebound,op.report.identity_work)||!same)return false;
  rs_fold displayed;auto output=s.output;output.memory=s.budgets.context;
  rs_conditional_chart_query_metrics checked{};
  if(!op.ready())return false;
  const bool shown=language.display(word.data(),word.size(),displayed,output,*s.budgets.scratch,op.remaining(),checked,op.err);
  if(!op.absorb(checked.work,op.report.verification_work,checked.cancelled)||!shown)return false;
  if(!checked.verified||checked.total!=expected.score||checked.ua!=expected.ua_score||
      displayed.observations().leaf_count()!=whole.observations().leaf_count())
    return fail(op.err,errc::invalid_graph,0,"induced optimizer whole identity TOTAL/UA differs");
  return op.take(op.report.control_work,0);
}
template<class S> void withdraw_session(S& s,bool controller_owned) noexcept {
  auto& session=s.cursor.session;if(!session.initialized)return;
  auto& p=session.progress;p.stale=!controller_owned;p.completed=false;p.completion=rs_local_session_completion::none;
  p.grammar.lower_available=p.grammar.upper_verified=p.pool.lower_available=p.pool.upper_verified=false;
  p.identity_verified=p.enriched=p.repartition_complete=p.placement_terminal=p.pool_one_away_terminal=p.parts_terminal=false;
  if(controller_owned){p.revision=s.model.revision;session.cycle_changed=true;}
  // External changes retain the old revision and fence advancement. Owned
  // publication preserves exact keys, RNG, USED, schedule and paid horizons.
}
} // namespace
bool rs_local_domain::optimize_induced_part(rs_local_query_basis expected,uint64_t part,
    rs_local_induced_optimize_limits requested,rs_local_induced_optimize_metrics& report,error& err,
    ogi::stop_token caller) noexcept {
  return optimize_induced_part_selected(expected,part,requested,report,err,caller,false);
}
bool rs_local_domain::optimize_induced_part_selected(rs_local_query_basis expected,uint64_t part,
    rs_local_induced_optimize_limits requested,rs_local_induced_optimize_metrics& report,error& err,
    ogi::stop_token caller,bool controller_owned,bool whole_scope) noexcept {
  report={};err={};
  if(!data_||!generation_)return fail(err,errc::invalid_graph,0,"induced optimizer needs a ready owner");
  auto& s=*data_;rs_local_domain_access::refresh(s);report.domain=s.progress;report.retained=s.verification.completed;
  report.input_generation=generation_;report.input_revision=report.result_revision=s.model.revision;report.part=part;
  report.before_total=report.score=s.verification.score;report.before_ua=report.ua=s.verification.ua_score;
  if(expected.owner!=this||expected.generation!=generation_||expected.revision!=s.model.revision){report.stale=true;
    return fail(err,errc::invalid_graph,expected.revision,"induced optimizer basis is stale");}
  if(controller_owned){const auto& p=s.cursor.session.progress;
    const bool rich_child=!whole_scope&&p.phase==rs_local_session_phase::repartition&&
      p.operation.repartition.family==rs_local_repartition_family::rich_children;
    const bool phase=whole_scope?(p.phase==rs_local_session_phase::family||p.phase==rs_local_session_phase::bracket):
      (rich_child||p.phase==rs_local_session_phase::parts);
    const bool policy=whole_scope||rich_child||(p.operation.profile==rs_local_session_profile::full_line&&
      p.operation.full_line_language==rs_local_full_line_language::induced_rich);
    if(!s.cursor.session.initialized||!p.active||p.stale||!phase||!policy||p.revision>s.model.revision)
      return fail(err,errc::invalid_graph,0,"automatic induced optimizer needs its owned scope boundary");
    // An earlier old-round/query in this SAME step may already have published.
    // Synchronize that owned revision before any epoch validation below.
    if(p.revision!=s.model.revision)withdraw_session(s,true);
  }
  if(s.prepared||s.ordinary||!s.verification.completed||!s.refinement.trials_known||
      s.budgets.context->current()||s.budgets.local_owner->current()||s.carriers[1-s.active].usable()||
      (!whole_scope&&part>=s.model.ports.size())||!valid(requested.kernel)||!requested.max_nodes||requested.max_nodes==none||
      !requested.max_edges||requested.max_edges==none||!requested.max_prefixes||requested.max_prefixes==none||
      !requested.max_objectives||requested.max_objectives==none)
    return fail(err,errc::invalid_graph,part,"induced optimizer needs closed ownership and finite limits");
  rs_local_trial_accounting trials{};if(!inspect_trials(trials,err))return false;
  const auto& retained=s.cursor.session;
  if(retained.initialized&&(s.cursor.acquisition.spent<retained.work_entry||trials.joint_trials<retained.trial_entry))
    return fail(err,errc::invalid_graph,0,"induced optimizer session paid ledger moved backwards");
  if(retained.initialized&&s.cursor.acquisition.spent-retained.work_entry>retained.progress.work_limit){
    report.stop=rs_local_induced_optimize_stop::work_limit;
    return fail(err,errc::resource_limit,0,"induced optimizer has no WORK within its retained session ceiling");}
  if(trials.joint_trials>trials.joint_ceiling||
      (retained.initialized&&trials.joint_trials-retained.trial_entry>retained.progress.trial_limit)){
    report.stop=rs_local_induced_optimize_stop::trial_limit;
    return fail(err,errc::resource_limit,0,"induced optimizer has no objectives within its retained session ceiling");}
  uint64_t quota=minimum(requested.max_objectives,trials.joint_ceiling-trials.joint_trials);
  if(retained.initialized)quota=minimum(quota,retained.progress.trial_limit-(trials.joint_trials-retained.trial_entry));
  report.objective_limit=quota;
  if(!quota){report.stop=rs_local_induced_optimize_stop::trial_limit;
    return fail(err,errc::resource_limit,0,"induced optimizer has no objective credit");}
  ogi::stop_source linked;const auto stop=[&]() noexcept{(void)linked.request_stop();};
  ogi::stop_callback a{caller,stop},b{requested.kernel.cancellation,stop};requested.kernel.cancellation=linked.get_token();
  operation op{s,requested.kernel,report,err};copy_observer copies{s.budgets};report.attempted=true;
  report.work_limit=op.limit;report.effective=op.kernel;report.effective.work.max_work=op.limit;report.effective.cancellation={};
  bool done{},publish{},adopt{};uint64_t whole_backings=s.progress.whole_backings;
  uint64_t retired_ports=s.progress.retired_ports,retired_contexts=s.progress.retired_contexts;
  {
    struct retire_inactive {decltype(s)& state;~retire_inactive(){clear_fold(state.carriers[1-state.active]);}} cleanup{s};
    local::values merged{*s.budgets.domain},identity{*s.budgets.domain},rebased{*s.budgets.domain};
    buffer<uint64_t> whole_members{*s.budgets.controller,true};
    rs_conditional_chart_builder language;
    done=[&]() noexcept {
      ogi::span<const uint64_t> members{};
      if(whole_scope){
        if(s.model.leaves>__SIZE_MAX__||!op.take(report.control_work)||!whole_members.reserve(size_t(s.model.leaves),err))return false;
        for(uint64_t rank=0;rank<s.model.leaves;++rank){
          if(!op.take(report.control_work)||!whole_members.push(rank,err))return false;
          s.budgets.controller->note_copy(sizeof(rank));
        }
        members={whole_members.data(),whole_members.size()};report.cut=s.carrier().root();
      }else if(!bind_part(s,part,members,report.cut,report.part_key,op))return false;
      report.members=members.size();
      if(!op.score(s.carrier(),report.source))return false;
      if(report.source.score!=s.verification.score||report.source.ua_score!=s.verification.ua_score)
        return fail(err,errc::invalid_graph,part,"induced optimizer current whole TOTAL/UA differs");
      {
        local::values current{*s.budgets.domain};local::metrics cost{};
        const bool represented=local::identity_from_carrier(s.model,s.carrier(),current,*s.budgets.scratch,op.remaining(),cost,err);
        if(!op.measured(cost,report.identity_work)||!represented||
            !verify_identity(s,s.model,s.language,s.carrier(),current,report.source,op))return false;
      }
      local::endpoint endpoint{*s.budgets.controller};
      {
        rs_induced_grammar grammar;
        if(!op.ready())return false;
        const rs_induced_limits limits{op.remaining(),requested.max_nodes,requested.max_edges};
        const bool restricted=grammar.initialize(s.language,members.data,members.size(),
          {s.budgets.local_owner,s.budgets.scratch},limits,report.restriction,err);
        if(!op.absorb(report.restriction.work,report.restriction_work,report.restriction.cancelled)||!restricted)return false;
        buffer<uint64_t> key{*s.budgets.context,true};
        if(!op.ready())return false;
        const rs_induced_search_limits searching{op.remaining(),requested.max_prefixes,quota};
        const bool searched=whole_scope?rs_induced_search_whole(grammar,s.carrier(),*s.budgets.context,
          *s.budgets.scratch,searching,key,report.search,err):
          rs_induced_search_context(grammar,s.carrier(),report.cut,*s.budgets.context,
            *s.budgets.scratch,searching,key,report.search,err);
        const bool paid=op.absorb(report.search.work,report.search_work,report.search.cancelled);
        report.actual_objectives=report.search.objectives;
        if(report.actual_objectives>quota)
          return fail(err,errc::overflow,report.actual_objectives,"induced search exceeded its admitted objective allowance");
        if(!add(s.refinement.acquisition_trials,report.actual_objectives,err))return false;
        if(!paid||!searched)return false;
        report.search_censored=report.search.censored||!report.search.completed;
        if(report.search.baseline_total!=report.source.score)
          return fail(err,errc::invalid_graph,part,"induced optimizer frozen exterior baseline differs");
        if(report.search.candidate_available){uint64_t cost{};bool cancelled{};
          // Structural placeholders confer no objective authority. The actual
          // whole TOTAL/UA is obtained independently after materialization.
          const bool assigned=endpoint.assign({key.data(),key.size()},members,0,0,op.remaining(),cost,cancelled,err);
          if(!op.absorb(cost,report.staging_work,cancelled)||!assigned)return false;
        }
      }
      if(!report.search.candidate_available){
        if(!op.score(s.carrier(),report.final))return false;
        return (report.final.score==report.source.score&&report.final.ua_score==report.source.ua_score)||
          fail(err,errc::invalid_graph,part,"induced optimizer unchanged whole verification differs");
      }
      const auto target=1-s.active;auto output=s.output;output.memory=target?s.budgets.alternate:s.budgets.primary;
      uint64_t materialized{};bool cancelled{};rs_joint_metrics emission{};
      if(!op.ready())return false;
      const bool emitted=rs_local_scaffold_access::materialize(s.carrier(),report.cut,endpoint,s.carriers[target],
        output,*s.budgets.scratch,op.remaining(),materialized,cancelled,emission,err);
      if(!op.absorb(materialized,report.materialize_work,cancelled)||!emitted||
          !op.score(s.carriers[target],report.candidate))return false;
      if(report.candidate.score!=report.search.candidate_total)
        return fail(err,errc::invalid_graph,part,"induced optimizer contextual TOTAL differs from fresh whole TOTAL");
      report.candidate_verified=true;adopt=report.candidate.score<report.source.score;
      if(whole_scope){
        // This endpoint is already a display of L. Neutral/worse displays add
        // no language; a strict adoption only rebinds the current identity.
        publish=adopt;
        if(adopt){local::metrics copied{};
          const bool preserved=local::copy(merged,s.model,op.remaining(),copied,err);
          if(!op.measured(copied,report.staging_work)||!preserved)return false;
        }
      }else{
        buffer<uint64_t> changed{*s.budgets.scratch,true};bool outside{};local::endpoint_stage_metrics staged{};
        const local::endpoint_stage_control control{&op,
          [](void* raw) noexcept{return static_cast<decltype(op)*>(raw)->remaining();},
          [](void* raw,uint64_t work,bool cancelled) noexcept {
            auto& current=*static_cast<decltype(op)*>(raw);return current.absorb(work,current.report.staging_work,cancelled);
          },nullptr};
        if(!local::stage_endpoint(s.model,s.carrier(),report.cut,endpoint,merged,*s.budgets.scratch,
            changed,outside,control,staged,err))return false;
        report.new_contexts=staged.new_contexts;report.retired_ports=staged.retired_ports;report.retired_contexts=staged.retired_contexts;
        publish=adopt||outside||!changed.empty()||staged.retired_ports||staged.retired_contexts;
      }
      if(!publish){
        if(!op.score(s.carrier(),report.final))return false;
        return (report.final.score==report.source.score&&report.final.ua_score==report.source.ua_score)||
          fail(err,errc::invalid_graph,part,"induced optimizer unchanged whole verification differs");
      }
      const auto& selected=adopt?s.carriers[target]:s.carrier();
      const auto& expected_score=adopt?report.candidate:report.source;
      local::metrics projected{};
      const bool normalized=local::identity_from_carrier(merged,selected,identity,*s.budgets.scratch,op.remaining(),projected,err);
      if(!op.measured(projected,report.identity_work)||!normalized)return false;
      uint64_t ports{},contexts{};local::metrics rebase{};
      const bool preserved=local::rebase(merged,identity,rebased,*s.budgets.scratch,op.remaining(),rebase,ports,contexts,err);
      if(!op.measured(rebase,report.rebase_work)||!preserved||
          !add(report.retired_ports,ports,err)||!add(report.retired_contexts,contexts,err)||
          !add(retired_ports,report.retired_ports,err)||!add(retired_contexts,report.retired_contexts,err))return false;
      local::metrics checked{};
      const bool valid_model=local::validate(rebased,*s.budgets.scratch,op.remaining(),checked,err);
      if(!op.measured(checked,report.staging_work)||!valid_model)return false;
      const bool bound=local::validate_epoch_model(rebased,s.cursor,op.remaining(),checked,err);
      if(!op.measured(checked,report.staging_work)||!bound)return false;
      rs_conditional_chart_update_metrics compiled{};
      if(!op.ready())return false;
      const bool built=conditional::configuration_access::initialize_local(language,selected,rebased,
        *s.budgets.domain,*s.budgets.scratch,op.remaining(),compiled,err,&s.language);
      if(!op.absorb(compiled.update.work,report.compile_work,compiled.update.cancelled)||!built)return false;
      if(!op.score(selected,report.round)||report.round.score!=expected_score.score||report.round.ua_score!=expected_score.ua_score)
        return err.code!=errc::none?false:fail(err,errc::invalid_graph,part,"induced optimizer round whole TOTAL/UA differs");
      if(!verify_identity(s,rebased,language,selected,identity,report.round,op))return false;
      const rs_fold* roots[]{&selected};buffer<local::backing_record> backings{*s.budgets.scratch,true};
      uint64_t inventory{};bool stopped{};
      const bool inventoried=rs_locus_trajectory_detail::access::observe_backings(roots,1,*s.budgets.scratch,
        backings,op.remaining(),inventory,stopped,err);
      if(!op.absorb(inventory,report.inventory_work,stopped)||!inventoried)return false;
      whole_backings=0;for(const auto& owner:backings){if(!op.take(report.inventory_work))return false;whole_backings+=uint64_t(owner.topology_bearing);}
      if(!op.score(selected,report.final)||report.final.score!=expected_score.score||report.final.ua_score!=expected_score.ua_score)
        return err.code!=errc::none?false:fail(err,errc::invalid_graph,part,"induced optimizer final whole TOTAL/UA differs");
      const bool query_bound=local::validate_query(s.queries,rebased,s.cursor,report.final.score,report.final.ua_score,
        op.remaining(),checked,err);
      if(!op.measured(checked,report.staging_work)||!query_bound)return false;
      const bool history_bound=local::validate_refinement(s.refinement,rebased,s.cursor,s.queries,
        report.final.score,report.final.ua_score,*s.budgets.scratch,op.remaining(),checked,err);
      if(!op.measured(checked,report.staging_work)||!history_bound)return false;
      return op.take(report.control_work,0);
    }();
    if(done&&(!op.take(report.control_work)||err.code!=errc::none))done=false;
    // Publication adds just this literal verification snapshot. Subsequent
    // private retirement frees storage and performs no tracked payload copy.
    uint64_t before_publication{},planned{};
    if(done){
      if(!copies.total(before_publication,err)||
          !checked_add(before_publication,publish?sizeof(rs_score_metrics):uint64_t{0},planned)||
          planned>none-s.progress.copy_bytes||
          (!controller_owned&&s.cursor.session.initialized&&planned>none-s.cursor.session.progress.copy_bytes)){
        done=false;fail(err,errc::overflow,0,"induced optimizer publication copy accounting overflows");
      }
    }
    if(done&&publish){
      conditional::configuration_access::exchange(s.language,language);
      rs_local_domain_access::exchange_values(s.model,rebased);
      if(adopt)s.active=1-s.active;
      s.verification=report.final;s.budgets.controller->note_copy(sizeof(rs_score_metrics));
      s.progress.retired_ports=retired_ports;s.progress.retired_contexts=retired_contexts;
      s.progress.whole_backings=whole_backings;s.progress.published=true;
      withdraw_session(s,controller_owned);
      report.published=true;report.adopted=adopt;report.result_revision=s.model.revision;
    }
  }
  report.work=s.cursor.acquisition.spent-op.entry;
  // Counter updates are arithmetic observations, not another payload copy or
  // objective evaluation. All transient providers have reached their boundary.
  if(!copies.total(report.copy_bytes,err)||!add(s.progress.copy_bytes,report.copy_bytes,err))done=false;
  auto& session=s.cursor.session;
  if(session.initialized){
    session.progress.work=s.cursor.acquisition.spent-session.work_entry;
    session.progress.trials=trials.joint_trials+report.actual_objectives-session.trial_entry;
    // Automatic calls are inside advance_session's eight-provider observer;
    // only standalone calls add their own session-copy increment here.
    if(!controller_owned&&!add(session.progress.copy_bytes,report.copy_bytes,err))done=false;
    if(session.progress.work>session.progress.work_limit||session.progress.trials>session.progress.trial_limit){
      fail(err,errc::overflow,0,"induced optimizer exceeded its retained session allowance");done=false;
    }
  }
  if(!done){
    report.cancelled|=linked.stop_requested();
    report.stop=report.cancelled?rs_local_induced_optimize_stop::cancelled:
      err.code==errc::unsupported?rs_local_induced_optimize_stop::unsupported:
      err.code==errc::resource_limit?!op.remaining().work.max_work?rs_local_induced_optimize_stop::work_limit:
        rs_local_induced_optimize_stop::resource_limit:rs_local_induced_optimize_stop::invalid;
    if(err.code==errc::none)fail(err,errc::invalid_graph,part,"induced optimizer private transaction did not complete");
  }else report.stop=report.search.stop==rs_induced_search_stop::prefix_limit?rs_local_induced_optimize_stop::prefix_limit:
    report.search.stop==rs_induced_search_stop::objective_limit?rs_local_induced_optimize_stop::objective_limit:
    !report.search.candidate_available?rs_local_induced_optimize_stop::no_endpoint:rs_local_induced_optimize_stop::complete;
  report.finished=done;report.completed=done&&report.search.completed;
  report.session_stale=session.initialized&&session.progress.revision!=s.model.revision;
  report.result_revision=s.model.revision;report.score=s.verification.score;report.ua=s.verification.ua_score;
  rs_local_domain_access::refresh(s);report.domain=s.progress;report.retained=s.verification.completed;return done;
}
} // namespace ogi_phylo
