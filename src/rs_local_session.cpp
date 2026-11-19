#include <ogi_phylo/rs_local_session.hpp>
#include "rs_local_session_internal.hpp"
#include "rs_local_contributor_domain_internal.hpp"
#include "rs_local_experiment_internal.hpp"
#include "rs_local_seam_factor_internal.hpp"
#include "rs_conditional_chart_internal.hpp"
#include "rs_local_line_internal.hpp"

namespace ogi_phylo {
namespace {
namespace local=rs_local_contributor_detail;
constexpr uint64_t none=__UINT64_MAX__;
uint64_t minimum(uint64_t a,uint64_t b) noexcept{return a<b?a:b;}
bool add(uint64_t& value,uint64_t n,error& err) noexcept {
  return checked_add(value,n,value)||fail(err,errc::overflow,n,"RS session counter overflows");
}
void clear_tokens(rs_local_session_limits& p) noexcept {
  p.kernel.cancellation={};p.local.kernel.cancellation={};p.ordinary.kernel.cancellation={};
  p.repartition.kernel.cancellation={};p.repartition.enrichment.kernel.cancellation={};p.repartition.rich_child.kernel.cancellation={};
  p.seam.search.kernel.cancellation={};p.tuples.kernel.cancellation={};p.family.family.kernel.cancellation={};
  p.rich.kernel.cancellation={};
}
rs_context_limits intersect(rs_context_limits a,const rs_context_limits& b) noexcept {
  a.work.max_work=minimum(a.work.max_work,b.work.max_work);a.max_classes=minimum(a.max_classes,b.max_classes);
  a.tile_classes=minimum(a.tile_classes,b.tile_classes);return a;
}
template<class S> rs_context_limits remaining(const S& s,ogi::stop_token stop={}) noexcept {
  const auto& r=s.cursor.session;auto out=r.progress.operation.kernel;
  const auto used=s.cursor.acquisition.spent>=r.work_entry?s.cursor.acquisition.spent-r.work_entry:__UINT64_MAX__;
  out.work.max_work=used<=r.progress.work_limit?r.progress.work_limit-used:0;
  out.work.max_work=minimum(out.work.max_work,s.cursor.remaining(local::work_role::acquisition,out.work.max_work));
  out.cancellation=stop;return out;
}
template<class S> bool take(S& s,uint64_t n,error& err,ogi::stop_token stop={}) noexcept {
  auto& r=s.cursor.session;uint64_t paid{};bool cancelled{};
  local::meter work{remaining(s,stop),paid,cancelled,err};const bool okay=work.take(n);
  return s.cursor.absorb(local::work_role::acquisition,paid,err)&&add(r.progress.control_work,paid,err)&&okay;
}
template<class S> bool absorb(S& s,uint64_t n,error& err) noexcept {
  if(n>remaining(s).work.max_work)return fail(err,errc::overflow,n,"session phase exceeded remaining WORK");
  return s.cursor.absorb(local::work_role::acquisition,n,err);
}
uint64_t phase_cap(uint64_t limit,uint64_t cycle,uint64_t cycles,rs_local_session_phase phase) noexcept {
  if(!cycles||cycle>=cycles)return limit;
  const auto base=(limit/cycles)*cycle+minimum(limit%cycles,cycle);
  const auto next=(limit/cycles)*(cycle+1)+minimum(limit%cycles,cycle+1),width=next-base;
  switch(phase){
    case rs_local_session_phase::enrichment:return base+width/3;
    case rs_local_session_phase::repartition:return base+width/2;
    case rs_local_session_phase::seams:return next-width/3;
    case rs_local_session_phase::pools:return next-width/4;
    case rs_local_session_phase::parts:return next-width/8;
    case rs_local_session_phase::family:return next-width/16;
    default:return next;
  }
}
template<class S> rs_context_limits share(const S& s,uint64_t pending,ogi::stop_token stop) noexcept {
  auto out=remaining(s,stop);const auto& r=s.cursor.session;
  const auto cap=phase_cap(r.progress.work_limit,r.cycle,r.progress.operation.max_part_rounds,r.progress.phase);
  const auto used=s.cursor.acquisition.spent-r.work_entry;
  out.work.max_work=minimum(out.work.max_work,used<=cap?cap-used:0);
  out.work.max_work=pending==__UINT64_MAX__?0:out.work.max_work/(pending+1);return out;
}
template<class S> uint64_t trial_share(const S& s,uint64_t joint,uint64_t pending) noexcept {
  const auto& r=s.cursor.session;if(joint<r.trial_entry||pending==__UINT64_MAX__)return 0;
  const auto cap=phase_cap(r.progress.trial_limit,r.cycle,r.progress.operation.max_part_rounds,r.progress.phase);
  const auto used=joint-r.trial_entry;return used<=cap?(cap-used)/(pending+1):0;
}
template<class S> void expose(S& s,rs_local_session_metrics& out,bool attempted=false) noexcept {
  rs_local_domain_access::refresh(s);const auto& r=s.cursor.session;
  out=r.initialized?r.progress:rs_local_session_metrics{};out.domain=s.progress;
  out.attempted=attempted;out.retained=s.verification.completed;out.cancelled=false;
  if(!out.completed)out.completion=rs_local_session_completion::none;
  if(!r.initialized)return;
  out.stale=r.progress.revision!=s.model.revision;
  if(out.stale){out.active=out.completed=false;out.completion=rs_local_session_completion::none;out.stop=rs_local_session_stop::stale;
    out.grammar.lower_available=out.pool.lower_available=out.grammar.upper_verified=out.pool.upper_verified=false;
    out.enriched=out.repartition_complete=out.placement_terminal=out.pool_one_away_terminal=out.parts_terminal=out.identity_verified=false;return;}
  if(out.grammar.revision!=s.model.revision)out.grammar.lower_available=out.grammar.upper_verified=false;
  if(out.pool.revision!=s.model.revision)out.pool.lower_available=out.pool.upper_verified=false;
  if(!out.grammar.upper_verified)out.identity_verified=false;
  if(r.pass_revision!=s.model.revision)out.repartition_complete=false;
  if(out.completed&&!out.grammar.lower_available){out.completed=false;out.completion=rs_local_session_completion::none;out.active=true;
    out.phase=rs_local_session_phase::bracket;out.identity_verified=false;}
}
template<class S> bool synchronize(S& s,error& err,ogi::stop_token stop={}) noexcept {
  auto& r=s.cursor.session;
  if(r.tasks.size()>s.cursor.part_keys.size())return fail(err,errc::invalid_graph,0,"session task keys shrank");
  while(r.tasks.size()<s.cursor.part_keys.size()){
    if(!take(s,1,err,stop)||!r.tasks.push(local::session_task{.key=r.tasks.size()},err))return false;
    s.budgets.controller->note_copy(sizeof(local::session_task));
  }
  r.progress.parts=r.tasks.size();return true;
}
struct copies {
  memory_budget* role[8]{};uint64_t before[8]{};
  template<class S> explicit copies(S& s) noexcept {
    memory_budget* all[]{s.budgets.controller,s.budgets.domain,s.budgets.observations,s.budgets.context,
      s.budgets.local_owner,s.budgets.scratch,s.budgets.primary,s.budgets.alternate};
    for(unsigned i=0;i<8;++i){role[i]=all[i];before[i]=all[i]->tracked_copy_bytes();}
  }
  bool finish(uint64_t& result,error& err) const noexcept {
    uint64_t delta{};for(unsigned i=0;i<8;++i){const auto now=role[i]->tracked_copy_bytes();
      if(now<before[i]||!add(delta,now-before[i],err))return false;}
    return add(result,delta,err);
  }
};
template<class S> bool bind_part(S& s,uint64_t key,uint64_t& port,uint64_t& cut,uint64_t cap,error& err,ogi::stop_token stop) noexcept {
  port=cut=none;
  const auto entry=s.cursor.acquisition.spent;
  const auto pay=[&]() noexcept {
    if(s.cursor.acquisition.spent-entry>=cap)return fail(err,errc::resource_limit,key,"part binding exhausted its fair WORK slice");
    return take(s,1,err,stop);
  };
  if(key>=s.cursor.part_keys.size())return fail(err,errc::invalid_graph,key,"session epoch key is absent");
  const auto range=s.cursor.part_keys[size_t(key)];
  if(range.first>s.cursor.part_members.size()||range.count>s.cursor.part_members.size()-range.first)
    return fail(err,errc::invalid_graph,key,"session epoch members are invalid");
  const ogi::span<const uint64_t> wanted{s.cursor.part_members.data()+size_t(range.first),size_t(range.count)};
  if(wanted.size()==s.cursor.original_leaves&&local::has_whole_envelope(s.model)){port=0;return pay();}
  for(size_t p=0;p<s.model.ports.size();++p){
    if(!pay())return false;
    if(p==0&&local::has_whole_envelope(s.model))continue;
    const auto& candidate=s.model.ports[p];
    if(candidate.members.count!=wanted.size()||uint8_t(candidate.role)!=s.cursor.part_roles[size_t(key)])continue;
    ogi::span<const uint64_t> actual{};if(!local::member_view(s.model,candidate.members,actual,err))return false;
    bool same=true;for(size_t i=0;i<wanted.size();++i){if(!pay())return false;
      if(wanted[i]!=actual[i]){same=false;break;}}
    if(same){if(port!=none)return fail(err,errc::invalid_graph,key,"session part binding is ambiguous");port=p;}
  }
  if(port==none){
    if(s.cursor.part_roles[size_t(key)]!=uint8_t(rs_conditional_port_role::optional))
      return fail(err,errc::invalid_graph,key,"session mandatory part disappeared");
    return true;
  }
  for(uint64_t id=0;id<s.carrier().node_count();++id){
    if(!pay())return false;
    const auto* node=s.carrier().node(id);if(!node||node->clade.count!=wanted.size())continue;
    auto cursor=s.carrier().begin_clade(id);uint64_t leaf{};bool same=true;
    for(const auto member:wanted){if(!pay())return false;
      if(!s.carrier().next_clade(cursor,leaf)||leaf!=member){same=false;break;}}
    if(same){if(cut!=none)return fail(err,errc::invalid_graph,key,"session current clade is ambiguous");cut=id;}
  }
  if(cut==none&&s.cursor.part_roles[size_t(key)]!=uint8_t(rs_conditional_port_role::optional))
    return fail(err,errc::invalid_graph,key,"session mandatory current clade is absent");
  return true;
}
bool line_terminal(rs_local_line_part_stop stop) noexcept {
  return stop==rs_local_line_part_stop::no_loci||stop==rs_local_line_part_stop::draw_terminal||
    stop==rs_local_line_part_stop::neighborhood_terminal;
}
rs_local_session_rich_stop rich_stop(rs_local_induced_optimize_stop stop) noexcept {
  switch(stop){
    case rs_local_induced_optimize_stop::none:return rs_local_session_rich_stop::none;
    case rs_local_induced_optimize_stop::complete:return rs_local_session_rich_stop::complete;
    case rs_local_induced_optimize_stop::no_endpoint:return rs_local_session_rich_stop::no_endpoint;
    case rs_local_induced_optimize_stop::prefix_limit:return rs_local_session_rich_stop::prefix_limit;
    case rs_local_induced_optimize_stop::objective_limit:return rs_local_session_rich_stop::objective_limit;
    case rs_local_induced_optimize_stop::work_limit:return rs_local_session_rich_stop::work_limit;
    case rs_local_induced_optimize_stop::trial_limit:return rs_local_session_rich_stop::trial_limit;
    case rs_local_induced_optimize_stop::resource_limit:return rs_local_session_rich_stop::resource_limit;
    case rs_local_induced_optimize_stop::cancelled:return rs_local_session_rich_stop::cancelled;
    case rs_local_induced_optimize_stop::unsupported:return rs_local_session_rich_stop::unsupported;
    case rs_local_induced_optimize_stop::invalid:return rs_local_session_rich_stop::invalid;
  }
  return rs_local_session_rich_stop::invalid;
}
template<class S> bool retired(S& s,size_t index,bool value,error& err) noexcept {
  auto& task=s.cursor.session.tasks[index];if(task.retired==value)return true;
  auto& count=s.cursor.session.progress.retired_parts;
  if(value){if(!add(count,1,err))return false;}
  else {if(!count)return fail(err,errc::invalid_graph,index,"session retired-part count moved backwards");--count;}
  task.retired=value;return true;
}
bool complete_chain(const rs_local_prepared_metrics& p) noexcept {
  if(!p.published||!p.completed||!p.starts||p.starts>8)return false;
  for(uint64_t i=0;i<p.starts&&i<8;++i)if(!p.start[i].duplicate_starts&&
      (!p.start[i].finished||p.start[i].outcome!=rs_local_refinement_outcome::complete))return false;
  return true;
}
enum class prepared_admission : uint8_t {publish,duplicate_only,incomplete,invalid};
prepared_admission admit_prepared(const rs_local_prepared_metrics& p) noexcept {
  if(!p.open||!p.starts||p.starts>8)return prepared_admission::invalid;
  if(p.retained)return prepared_admission::publish;
  bool duplicates=p.completed&&p.starts_started==p.starts&&!p.starts_completed&&
    p.active_start==p.starts&&!p.candidates_scored&&!p.seed_evaluations;
  for(uint64_t i=0;i<p.starts;++i){const auto& start=p.start[i];
    // A completed retained arrival cannot disappear from the global bank.
    if(start.seed_ready||start.prefix_ready||start.selected_endpoints||
       start.stop==rs_local_refinement_stop::invalid)return prepared_admission::invalid;
    duplicates&=start.duplicate_starts!=0;
  }
  if(p.completed)return duplicates?prepared_admission::duplicate_only:prepared_admission::invalid;
  return prepared_admission::incomplete;
}
rs_local_session_stop prepared_censor(const rs_local_prepared_metrics& p) noexcept {
  for(uint64_t i=0;i<p.starts&&i<8;++i)switch(p.start[i].stop){
    case rs_local_refinement_stop::trial_limit:return rs_local_session_stop::trial_limit;
    case rs_local_refinement_stop::work_limit:return rs_local_session_stop::work_limit;
    case rs_local_refinement_stop::key_limit:return rs_local_session_stop::resource_limit;
    default:break;
  }
  return rs_local_session_stop::neighborhood_limit;
}
// Maximal reached real PLAN clades are atoms; the remaining fixed leaves fill
// the exact whole cover. Required clades are independently protected by seam.
template<class S> bool atom_cover(S& s,buffer<uint64_t>& atoms,rs_context_limits cap,error& err) noexcept {
  const auto entry=s.cursor.acquisition.spent;
  const auto pay=[&]() noexcept {
    if(s.cursor.acquisition.spent-entry>=cap.work.max_work)
      return fail(err,errc::resource_limit,0,"session atom cover exhausted its WORK share");
    return take(s,1,err,cap.cancellation);
  };
  buffer<uint64_t> cuts{*s.budgets.controller,true},pending{*s.budgets.controller,true};
  for(const auto& task:s.cursor.session.tasks){
    uint64_t port{},cut{};const auto used=s.cursor.acquisition.spent-entry;
    if(used>=cap.work.max_work||!bind_part(s,task.key,port,cut,cap.work.max_work-used,err,cap.cancellation))return false;
    if(port!=none&&cut!=none){if(!pay()||!cuts.push(cut,err))return false;s.budgets.controller->note_copy(sizeof(uint64_t));}
  }
  if(!pay()||!pending.push(s.carrier().root(),err))return false;
  s.budgets.controller->note_copy(sizeof(uint64_t));uint64_t visited{};
  while(!pending.empty()){
    if(!pay()||++visited>s.carrier().node_count())return err.code!=errc::none?false:
      fail(err,errc::invalid_graph,0,"session atom topology is not a fixed tree");
    const auto id=pending[pending.size()-1];pending.pop();const auto* node=s.carrier().node(id);
    if(!node)return fail(err,errc::invalid_graph,id,"session atom node is absent");
    bool selected=false;for(const auto cut:cuts){if(!pay())return false;selected|=cut==id;}
    if(selected||!node->partition_count){
      if(atoms.size()>=s.cursor.session.progress.operation.seam.search.max_atoms)
        return fail(err,errc::resource_limit,id,"session exact atom cover exceeds max_atoms");
      if(!pay()||!atoms.push(id,err))return false;
      s.budgets.controller->note_copy(sizeof(uint64_t));
      continue;
    }
    const auto* partition=node->partition_count==1?s.carrier().partition(node->partitions_begin):nullptr;
    if(!partition||partition->slot_count!=2)return fail(err,errc::invalid_graph,id,"session atom carrier is not fixed binary");
    for(unsigned i=0;i<2;++i){if(!pay())return false;const auto* slot=s.carrier().slot(partition->slots_begin+i);
      if(!slot||slot->alternative_count!=1)return fail(err,errc::invalid_graph,id,"session atom child is not fixed");
      const auto child=s.carrier().alternative(slot->alternatives_begin);
      if(child>=id||!pending.push(child,err))return err.code!=errc::none?false:
        fail(err,errc::invalid_graph,id,"session atom child order is invalid");
      s.budgets.controller->note_copy(sizeof(uint64_t));
    }
  }
  return true;
}
template<class S> bool full_bracket(S& s,rs_context_limits cap,rs_local_session_bracket& out,error& err) noexcept {
  out=rs_local_session_bracket{};const auto entry=s.cursor.acquisition.spent;
  const auto limits=[&]() noexcept {auto k=intersect(remaining(s,cap.cancellation),cap);
    const auto used=s.cursor.acquisition.spent-entry;k.work.max_work=used<cap.work.max_work?cap.work.max_work-used:0;return k;};
  if(!s.model.expressions.nodes.empty()){
    buffer<uint64_t> members{*s.budgets.controller,true};
    if(!members.reserve(size_t(s.model.leaves),err))return false;
    for(uint64_t rank=0;rank<s.model.leaves;++rank){
      if(!limits().work.max_work||!take(s,1,err,cap.cancellation)||!members.push(rank,err))return false;
      s.budgets.controller->note_copy(sizeof(rank));
    }
    uint64_t lower{};
    {
      rs_induced_grammar grammar;rs_induced_metrics built{};
      const auto& policy=s.cursor.session.progress.operation.rich;
      const bool initialized=grammar.initialize(s.language,members.data(),members.size(),
        {s.budgets.context,s.budgets.scratch},{limits(),policy.max_nodes,policy.max_edges},built,err);
      if(!absorb(s,built.work,err)||!initialized)return false;
      buffer<rs_induced_row> rows{*s.budgets.local_owner};rs_induced_response_metrics bound{};
      const bool bounded=grammar.envelopes(*s.budgets.scratch,*s.budgets.local_owner,limits(),rows,bound,err);
      if(!absorb(s,bound.work,err)||!bounded||!bound.completed)return false;
      lower=bound.reference_relaxation;
    }
    rs_conditional_chart_detail::builder_view view{};
    if(!limits().work.max_work||!take(s,1,err,cap.cancellation)||
       !rs_conditional_chart_detail::configuration_access::view(s.language,view,err))return false;
    if(view.source_count!=1||!view.ordered||!view.ordered[0]||!view.ordered[0]->shares_backing(s.carrier()))
      return fail(err,errc::invalid_graph,0,"rich bracket current carrier identity differs");
    rs_score_metrics identity{};const auto available=limits();
    const bool scored=available.work.max_work&&s.carrier().score({available.work.max_work},identity,err,s.budgets.scratch);
    if(!absorb(s,identity.work,err)||!scored||!identity.completed)return false;
    if(identity.score!=s.verification.score||identity.ua_score!=s.verification.ua_score||lower>identity.score)
      return fail(err,errc::invalid_graph,0,"rich full-language bracket differs from current whole TOTAL/UA");
    out={rs_local_session_bound_domain::full_grammar,s.model.revision,uint64_t(s.model.ports.size()),
      uint64_t(s.model.partitions.size()),uint64_t(s.model.contexts.size()),lower,identity.score,identity.ua_score,true,true};
    return true;
  }
  rs_conditional_chart_query_metrics bound{};
  const bool bounded=s.language.bound_prefix(nullptr,0,*s.budgets.scratch,limits(),bound,err);
  if(!absorb(s,bound.work,err)||!bounded||!bound.completed||!bound.prefix.present)return false;
  buffer<uint64_t> selectors{*s.budgets.controller,true};
  buffer<rs_conditional_chart_choice> word{*s.budgets.controller,true};
  if(!selectors.resize(s.model.ports.size(),err))return false;
  for(auto& value:selectors){
    if(!limits().work.max_work)return fail(err,errc::resource_limit,0,"session identity selection exhausted its WORK share");
    if(!take(s,1,err,cap.cancellation))return false;
    value=0;
    s.budgets.controller->note_copy(sizeof(uint64_t));
  }
  {
    rs_conditional_chart_detail::coherent_query query{*s.budgets.local_owner,*s.budgets.scratch};
    rs_conditional_chart_detail::coherent_query_metrics measured{};
    const bool prepared=query.initialize(s.language,limits(),measured,err);
    if(!absorb(s,measured.work,err)||!prepared)return false;
    measured={};const bool selected=query.canonical(selectors.data(),selectors.size(),word,limits(),measured,err);
    if(!absorb(s,measured.work,err)||!selected)return false;
  }
  const auto target=1-s.active;auto output=s.output;output.memory=target?s.budgets.alternate:s.budgets.primary;
  rs_conditional_chart_query_metrics identity{};bool displayed{};
  {rs_fold witness;displayed=s.language.display(word.data(),word.size(),witness,output,*s.budgets.scratch,limits(),identity,err);}
  if(!absorb(s,identity.work,err)||!displayed)return false;
  if(!identity.verified||identity.total!=s.verification.score||identity.ua!=s.verification.ua_score||
     bound.prefix.lower_bound>identity.total)return fail(err,errc::invalid_graph,0,"session full-grammar bracket or represented identity differs");
  out={rs_local_session_bound_domain::full_grammar,s.model.revision,uint64_t(s.model.ports.size()),
    uint64_t(s.model.partitions.size()),uint64_t(s.model.contexts.size()),bound.prefix.lower_bound,identity.total,identity.ua,true,true};
  return true;
}
} // namespace

bool rs_local_domain::inspect_session(rs_local_session_metrics& report,error& err) const noexcept {
  report=rs_local_session_metrics{};err={};
  if(!data_)return fail(err,errc::invalid_graph,0,"session status needs a ready domain");
  expose(*data_,report);return true;
}
bool rs_local_domain::discard_session(rs_local_session_metrics& report,error& err) noexcept {
  report=rs_local_session_metrics{};err={};
  if(!data_)return fail(err,errc::invalid_graph,0,"session discard needs a ready domain");
  expose(*data_,report,data_->cursor.session.initialized);
  local::clear_session(data_->cursor.session);
  report.active=report.completed=false;report.completion=rs_local_session_completion::none;report.phase=rs_local_session_phase::none;report.stop=rs_local_session_stop::none;
  report.grammar=report.pool=rs_local_session_bracket{};report.identity_verified=false;return true;
}
bool rs_local_domain::begin_session(rs_local_query_basis expected,rs_local_session_limits requested,
    rs_local_session_metrics& report,error& err,ogi::stop_token caller) noexcept {
  report=rs_local_session_metrics{};err={};
  if(!data_||!generation_)return fail(err,errc::invalid_graph,0,"session begin needs a ready domain");
  auto& s=*data_;expose(s,report);
  if(expected.owner!=this||expected.generation!=generation_||expected.revision!=s.model.revision){report.stale=true;
    return fail(err,errc::invalid_graph,expected.revision,"session begin basis is stale");}
  if(s.cursor.session.initialized||s.prepared||s.ordinary||!s.verification.completed||!s.refinement.trials_known)
    return fail(err,errc::invalid_graph,0,"session begin requires closed owners and discarded prior scheduling");
  auto policy=requested;clear_tokens(policy);
  policy.kernel=intersect(policy.kernel,intersect(s.model.limits.kernel,s.cursor.policy.search.local.kernel));
  if(!local::valid_session_policy(policy,err))return false;
  if(policy.kernel.max_classes<s.model.classes)return fail(err,errc::resource_limit,0,"session class ceiling is incomplete");
  rs_local_trial_accounting trial{};if(!inspect_trials(trial,err))return false;
  if(trial.joint_trials>=trial.joint_ceiling)return fail(err,errc::resource_limit,0,"session has no joint trials");
  ogi::stop_source linked;const auto stop=[&]() noexcept{(void)linked.request_stop();};
  ogi::stop_callback a{caller,stop},b{requested.kernel.cancellation,stop},c{requested.local.kernel.cancellation,stop},
    d{requested.ordinary.kernel.cancellation,stop},e{requested.repartition.kernel.cancellation,stop},
    f{requested.repartition.enrichment.kernel.cancellation,stop},g{requested.seam.search.kernel.cancellation,stop},
    h{requested.tuples.kernel.cancellation,stop},j{requested.family.family.kernel.cancellation,stop},
    k{requested.rich.kernel.cancellation,stop},l{requested.repartition.rich_child.kernel.cancellation,stop};
  if(linked.stop_requested()){report.cancelled=true;return fail(err,errc::resource_limit,0,"session begin cancelled");}
  auto& r=s.cursor.session;copies copied{s};r.work_entry=s.cursor.acquisition.spent;r.trial_entry=trial.joint_trials;
  r.progress.operation=policy;r.progress.work_limit=s.cursor.remaining(local::work_role::acquisition,policy.kernel.work.max_work);
  r.progress.trial_limit=minimum(policy.max_trials,trial.joint_ceiling-trial.joint_trials);
  r.progress.input_revision=r.progress.revision=s.model.revision;
  r.progress.phase=rs_local_session_phase::enrichment;r.progress.active=true;r.line_rng=policy.seed;r.pass_revision=s.model.revision;
  const bool initialized=r.progress.work_limit&&synchronize(s,err,linked.get_token());
  r.progress.work=s.cursor.acquisition.spent-r.work_entry;
  const bool observed=copied.finish(r.progress.copy_bytes,err);
  if(!initialized||!observed){report=r.progress;rs_local_domain_access::refresh(s);report.domain=s.progress;
    report.attempted=true;report.active=false;report.retained=s.verification.completed;report.cancelled=linked.stop_requested();
    if(err.code==errc::none)fail(err,errc::resource_limit,0,"session cannot admit logical tasks");
    local::clear_session(r);return false;}
  r.initialized=true;r.split_end=r.tasks.size();expose(s,report,true);return true;
}
bool rs_local_domain::automatic_induced_part(uint64_t index,uint64_t key,uint64_t work_entry,uint64_t work_limit,
    uint64_t joint_entry,uint64_t objective_limit,bool& adopted,error& err,ogi::stop_token caller) noexcept {
  adopted=false;auto& r=data_->cursor.session;
  if(index>=r.tasks.size()||key>=data_->cursor.part_keys.size()||
      r.tasks[size_t(index)].key!=key||data_->cursor.acquisition.spent<work_entry)
    return fail(err,errc::invalid_graph,key,"automatic rich visit lost its exact task or paid entry");
  const auto members=data_->cursor.part_keys[size_t(key)].count;
  if(members<2||members==data_->cursor.original_leaves)return true;
  const auto left=[&]() noexcept {
    auto limits=intersect(remaining(*data_,caller),data_->cursor.session.progress.operation.rich.kernel);
    const auto used=data_->cursor.acquisition.spent-work_entry;
    limits.work.max_work=minimum(limits.work.max_work,used<=work_limit?work_limit-used:0);return limits;
  };
  const auto skipped=[&](rs_local_session_rich_stop stop,rs_local_session_stop session_stop) noexcept {
    auto& session=data_->cursor.session;auto& task=session.tasks[size_t(index)];
    rs_local_session_rich_metrics record{};record.part_key=key;
    record.input_revision=record.result_revision=data_->model.revision;record.stop=stop;record.censored=true;
    session.progress.rich=record;data_->budgets.controller->note_copy(sizeof(record));
    task.rich_refuted_revision=0;task.rich_stop=stop;task.terminal=false;
    session.censored=true;session.progress.stop=session_stop;return true;
  };
  if(!left().work.max_work)return skipped(rs_local_session_rich_stop::work_limit,rs_local_session_stop::work_limit);
  uint64_t port{},cut{};
  if(!bind_part(*data_,key,port,cut,left().work.max_work,err,caller)){
    if(err.code!=errc::resource_limit||caller.stop_requested())return false;
    err={};return skipped(rs_local_session_rich_stop::work_limit,rs_local_session_stop::work_limit);
  }
  if(!retired(*data_,size_t(index),port==none,err))return false;
  if(port==none){data_->cursor.session.tasks[size_t(index)].terminal=true;return true;}
  if(cut==none)return skipped(rs_local_session_rich_stop::unsupported,rs_local_session_stop::neighborhood_limit);
  auto& task=data_->cursor.session.tasks[size_t(index)];
  if(task.rich_refuted_revision==data_->model.revision)return true;
  if(task.rich_queries>=data_->cursor.session.progress.operation.max_part_rounds)
    return skipped(rs_local_session_rich_stop::round_limit,rs_local_session_stop::round_limit);
  rs_local_trial_accounting trials{};if(!inspect_trials(trials,err))return false;
  if(trials.joint_trials<joint_entry)return fail(err,errc::invalid_graph,key,"automatic rich joint ledger moved backwards");
  const auto used=trials.joint_trials-joint_entry;
  if(used>objective_limit)return fail(err,errc::overflow,used,"old round exceeded its original fair objective share");
  const auto quota=objective_limit-used;
  if(!quota)return skipped(rs_local_session_rich_stop::trial_limit,rs_local_session_stop::trial_limit);
  if(!left().work.max_work)return skipped(rs_local_session_rich_stop::work_limit,rs_local_session_stop::work_limit);
  auto limits=data_->cursor.session.progress.operation.rich;limits.kernel=left();
  limits.max_objectives=minimum(limits.max_objectives,quota);
  rs_local_query_basis basis{};if(!query_basis(basis,err))return false;
  rs_local_induced_optimize_metrics result{};
  const bool finished=optimize_induced_part_selected(basis,port,limits,result,err,caller,true);
  auto& session=data_->cursor.session;auto& current=session.tasks[size_t(index)];
  rs_local_session_rich_metrics record{};record.part_key=key;
  record.input_revision=result.input_revision;record.result_revision=result.result_revision;
  record.work=result.work;record.objectives=result.actual_objectives;record.prefixes=result.search.prefixes;
  record.new_contexts=result.new_contexts;record.before_total=result.before_total;
  record.candidate_available=result.search.candidate_available&&result.candidate_verified;
  record.candidate_total=record.candidate_available?result.search.candidate_total:0;record.after_total=result.score;
  record.stop=rich_stop(result.stop);record.attempted=result.attempted;record.finished=finished&&result.finished;
  record.completed=record.finished&&result.completed;record.optimal=record.completed&&result.search.optimal;
  record.published=result.published;record.adopted=result.adopted;
  record.censored=result.attempted&&(!record.finished||!record.completed||result.search_censored);
  record.refuted=record.finished&&record.completed&&record.optimal&&!record.censored&&!record.published&&!record.adopted&&
    record.input_revision==record.result_revision&&record.result_revision==data_->model.revision&&
    result.search.best_total==result.before_total;
  current.rich_refuted_revision=record.refuted?record.input_revision:0;current.rich_stop=record.stop;
  if(result.attempted){
    current.rich_attempt_revision=record.input_revision;current.rich_result_revision=record.result_revision;
    if(!add(current.rich_queries,1,err)||!add(session.progress.rich_queries,1,err)||
       !add(current.rich_completed,record.completed?1:0,err)||!add(session.progress.rich_completed,record.completed?1:0,err)||
       !add(current.rich_censors,record.censored?1:0,err)||!add(session.progress.rich_censors,record.censored?1:0,err)||
       !add(session.progress.rich_publications,record.published?1:0,err)||!add(session.progress.rich_adoptions,record.adopted?1:0,err)||
       !add(session.progress.rich_work,record.work,err)||!add(session.progress.rich_objectives,record.objectives,err)||
       !add(session.progress.new_contexts,record.new_contexts,err))return false;
  }
  session.progress.rich=record;data_->budgets.controller->note_copy(sizeof(record));adopted=record.adopted;
  if(record.published){current.terminal=false;current.rich_refuted_revision=0;}
  if(record.censored){session.censored=true;
    session.progress.stop=record.stop==rs_local_session_rich_stop::trial_limit||record.stop==rs_local_session_rich_stop::objective_limit?
      rs_local_session_stop::trial_limit:record.stop==rs_local_session_rich_stop::prefix_limit?
      rs_local_session_stop::prefix_limit:rs_local_session_stop::resource_limit;}
  if(!finished){
    if(caller.stop_requested()||(err.code!=errc::resource_limit&&err.code!=errc::unsupported))return false;
    session.censored=true;err={};
  }
  // W/J are already paid by the transaction; the enclosing eight-provider
  // observer accounts for its session copies. No metric is re-absorbed here.
  return true;
}
rs_scaffold_outcome rs_local_domain::advance_session(uint64_t max_steps,rs_local_session_metrics& report,
    error& err,ogi::stop_token caller) noexcept {
  report=rs_local_session_metrics{};err={};
  if(!data_)return fail(err,errc::invalid_graph,0,"session advance needs a ready domain"),rs_scaffold_outcome::unavailable;
  expose(*data_,report);
  if(!max_steps)return report.completed?rs_scaffold_outcome::complete:rs_scaffold_outcome::retained_incomplete;
  if(max_steps==__UINT64_MAX__||!data_->cursor.session.initialized||report.stale||data_->prepared||data_->ordinary)
    return fail(err,errc::invalid_graph,0,"session advance needs current closed scheduling"),rs_scaffold_outcome::unavailable;
  if(report.phase==rs_local_session_phase::bracket&&!report.completed){
    auto& p=data_->cursor.session.progress;p.phase=rs_local_session_phase::bracket;p.active=true;p.completed=false;p.identity_verified=false;
  }
  if(!data_->cursor.session.progress.active)return report.completed?rs_scaffold_outcome::complete:rs_scaffold_outcome::retained_incomplete;
  copies copied{*data_};bool okay=true,attempted{},cancelled{},ordinary_unsupported{};
  auto prepared_policy=rs_local_enrichment_proposal_policy::all_pairs;
  for(uint64_t step=0;step<max_steps&&data_->cursor.session.progress.active;++step){
    if(caller.stop_requested()){cancelled=true;break;}
    rs_local_trial_accounting before_trials{};if(!inspect_trials(before_trials,err)){okay=false;break;}
    auto& initial=data_->cursor.session;
    if(data_->cursor.acquisition.spent<initial.work_entry||before_trials.joint_trials<initial.trial_entry){
      okay=fail(err,errc::invalid_graph,0,"session paid history moved backwards");break;}
    initial.progress.work=data_->cursor.acquisition.spent-initial.work_entry;
    initial.progress.trials=before_trials.joint_trials-initial.trial_entry;
    attempted=true;
    if(!remaining(*data_,caller).work.max_work){initial.progress.stop=rs_local_session_stop::work_limit;
      initial.progress.phase=rs_local_session_phase::stopped;initial.progress.active=false;initial.censored=true;break;}
    if(!synchronize(*data_,err,caller)||!take(*data_,1,err,caller)){okay=false;break;}
    const auto phase=initial.progress.phase;
    rs_local_domain_access::refresh(*data_);
    const auto old_revision=data_->model.revision;
    bool live_adopted{};
    bool fresh_enriched{},fresh_split{},fresh_seam{},fresh_pool{},fresh_parts{},fresh_identity{};
    switch(phase){
      case rs_local_session_phase::enrichment:
      case rs_local_session_phase::parts:{
        if(!data_->model.expressions.nodes.empty()&&
            (phase==rs_local_session_phase::enrichment||data_->cursor.session.progress.operation.profile!=rs_local_session_profile::full_line)){
          auto& r=data_->cursor.session;r.censored=true;r.progress.stop=rs_local_session_stop::neighborhood_limit;
          if(phase==rs_local_session_phase::enrichment){
            r.split_end=r.tasks.size();r.progress.next_part=r.progress.next_start=0;r.pass_revision=data_->model.revision;
            r.pass_growth=r.pass_incomplete=false;r.progress.phase=rs_local_session_phase::repartition;
          }else r.progress.phase=rs_local_session_phase::family;
          break;
        }
        if(phase==rs_local_session_phase::parts&&data_->cursor.session.progress.operation.profile==rs_local_session_profile::full_line){
          if(data_->ordinary){rs_local_enrichment_metrics retired{};if(!discard_ordinary_enrichment(retired,err)){okay=false;break;}}
          auto& r=data_->cursor.session;
          const bool automatic=r.progress.operation.full_line_language==rs_local_full_line_language::induced_rich;
          if(r.progress.next_part>=r.tasks.size()){
            fresh_parts=true;
            for(size_t i=0;i<r.tasks.size();++i){if(!take(*data_,1,err,caller)){okay=false;break;}
              auto& task=r.tasks[i];
              if(automatic&&data_->cursor.part_keys[size_t(task.key)].count==data_->cursor.original_leaves)continue;
              if(automatic&&data_->cursor.part_keys[size_t(task.key)].count!=data_->cursor.original_leaves){
                uint64_t port{},cut{};const auto cap=share(*data_,r.tasks.size()-i,caller);
                if(!bind_part(*data_,task.key,port,cut,cap.work.max_work,err,caller)){
                  if(err.code==errc::resource_limit&&!caller.stop_requested()){
                    r.censored=true;r.progress.stop=rs_local_session_stop::work_limit;fresh_parts=false;err={};break;}
                  okay=false;break;
                }
                if(!retired(*data_,i,port==none,err)){okay=false;break;}
                if(port!=none&&(cut==none||(data_->cursor.part_keys[size_t(task.key)].count>=2&&
                    task.rich_refuted_revision!=data_->model.revision)))fresh_parts=false;
              }
              if(!task.retired&&(!task.terminal||task.line_revision!=data_->model.revision))fresh_parts=false;
            }
            r.progress.phase=rs_local_session_phase::family;r.progress.next_part=0;if(!add(r.progress.part_rounds,1,err))okay=false;break;
          }
          const auto index=r.progress.next_part,key=r.tasks[size_t(index)].key;
          const auto members=data_->cursor.part_keys[size_t(key)].count;
          const bool rich_visit=automatic&&members>=2&&members<data_->cursor.original_leaves;
          r.tasks[size_t(index)].terminal=false;
          auto cap=share(*data_,r.tasks.size()-index,caller);const auto visit_quota=trial_share(*data_,before_trials.joint_trials,r.tasks.size()-index);
          if(!cap.work.max_work||!visit_quota){r.censored=true;r.tasks[size_t(index)].line_stop=visit_quota?rs_local_line_part_stop::work_limit:rs_local_line_part_stop::trial_limit;
            r.progress.stop=visit_quota?rs_local_session_stop::work_limit:rs_local_session_stop::trial_limit;
            if(rich_visit){rs_local_session_rich_metrics skipped{};skipped.part_key=key;
              skipped.input_revision=skipped.result_revision=data_->model.revision;skipped.censored=true;
              skipped.stop=visit_quota?rs_local_session_rich_stop::work_limit:rs_local_session_rich_stop::trial_limit;
              r.progress.rich=skipped;data_->budgets.controller->note_copy(sizeof(skipped));
              r.tasks[size_t(index)].rich_refuted_revision=0;r.tasks[size_t(index)].rich_stop=skipped.stop;}
            ++r.progress.next_part;break;}
          if(data_->cursor.part_keys[size_t(key)].count==data_->cursor.original_leaves){
            r.tasks[size_t(index)].terminal=true;r.tasks[size_t(index)].line_revision=data_->model.revision;++r.progress.next_part;break;}
          const auto entry=data_->cursor.acquisition.spent;const auto visit_cap=cap.work.max_work;
          const auto legacy_cap=rich_visit?visit_cap-(visit_cap/3+uint64_t(visit_cap%3!=0)):visit_cap;
          const auto quota=rich_visit?visit_quota-(visit_quota/3+uint64_t(visit_quota%3!=0)):visit_quota;
          cap.work.max_work=legacy_cap;
          buffer<rs_conditional_chart_choice> winner{*data_->budgets.controller,true};
          const auto finish_rich=[&](bool legacy_terminal,bool legacy_adopted) noexcept {
            // Old selected-word coordinates have been consumed or censored.
            // Retire their controller storage before entering the new family.
            winner=buffer<rs_conditional_chart_choice>{*data_->budgets.controller,true};
            bool rich_adopted{};
            const bool finished=automatic_induced_part(index,key,entry,visit_cap,before_trials.joint_trials,
              visit_quota,rich_adopted,err,caller);
            auto& session=data_->cursor.session;auto& task=session.tasks[size_t(index)];
            if(rich_adopted&&live_adopted&&!add(session.progress.adoptions,1,err))return false;
            live_adopted|=rich_adopted;
            if(!finished)return false;
            task.terminal=task.retired||(legacy_terminal&&task.line_revision==data_->model.revision&&
              (!rich_visit||task.rich_refuted_revision==data_->model.revision));
            if(!legacy_adopted&&!rich_adopted){
              if(!task.terminal){session.censored=true;
                if(session.progress.stop==rs_local_session_stop::none)session.progress.stop=rs_local_session_stop::neighborhood_limit;}
              ++session.progress.next_part;
            }else if(task.retired)++session.progress.next_part;
            return true;
          };
          if(!data_->model.expressions.nodes.empty()){
            // A PLAN word cannot resolve hidden OR choices. Keep USED/RNG
            // history and leave the old neighborhood unresolved, then search
            // the proper rich family and the joint whole-L family normally.
            r.tasks[size_t(index)].line_stop=rs_local_line_part_stop::search_censored;r.censored=true;
            if(automatic){if(!finish_rich(false,false))okay=false;}
            else ++r.progress.next_part;
            break;
          }
          if(rich_visit&&line_terminal(r.tasks[size_t(index)].line_stop)&&
              r.tasks[size_t(index)].line_revision==data_->model.revision){
            if(!finish_rich(true,false))okay=false;
            break;
          }
          if(rich_visit&&(!legacy_cap||!quota)){
            r.tasks[size_t(index)].line_stop=quota?rs_local_line_part_stop::work_limit:rs_local_line_part_stop::trial_limit;
            r.censored=true;if(!finish_rich(false,false))okay=false;break;
          }
          uint64_t port{},cut{};
          if(!bind_part(*data_,key,port,cut,cap.work.max_work,err,caller)){
            if(automatic&&err.code==errc::resource_limit&&!caller.stop_requested()){
              err={};r.censored=true;r.tasks[size_t(index)].line_stop=rs_local_line_part_stop::work_limit;
              if(!finish_rich(false,false))okay=false;
              break;
            }
            okay=false;break;
          }
          if(port==none||cut==none){if(port==none&&!r.tasks[size_t(index)].retired){r.tasks[size_t(index)].retired=true;if(!add(r.progress.retired_parts,1,err)){okay=false;break;}}
            r.tasks[size_t(index)].terminal=port==none;r.tasks[size_t(index)].line_revision=data_->model.revision;
            if(port!=none){r.censored=true;r.tasks[size_t(index)].line_stop=rs_local_line_part_stop::search_censored;}
            if(automatic){if(!finish_rich(port==none,false))okay=false;break;}
            ++r.progress.next_part;break;}
          if(automatic&&!retired(*data_,size_t(index),false,err)){okay=false;break;}
          if(r.tasks[size_t(index)].line_rounds>=r.progress.operation.max_part_rounds){r.tasks[size_t(index)].line_stop=rs_local_line_part_stop::round_limit;r.censored=true;
            r.progress.stop=rs_local_session_stop::round_limit;
            if(automatic){if(!finish_rich(false,false))okay=false;break;}
            ++r.progress.next_part;break;}
          rs_local_line_round_metrics measured{};
          const auto used=data_->cursor.acquisition.spent-entry;cap.work.max_work=used<cap.work.max_work?cap.work.max_work-used:0;
          auto searching=cap;searching.work.max_work/=2;
          const bool rounded=rs_local_domain_access::line_round(*data_,key,port,cut,searching,quota,winner,measured,err);
          if(!add(data_->cursor.session.progress.copy_bytes,measured.temporary_copy_bytes,err)){okay=false;break;}
          if(!rounded){
            auto& failed=data_->cursor.session;auto& task=failed.tasks[size_t(index)];
            measured.stop=caller.stop_requested()?rs_local_line_part_stop::cancelled:
              err.code==errc::resource_limit?rs_local_line_part_stop::work_limit:rs_local_line_part_stop::invalid;
            measured.next_rng=failed.line_rng;measured.result_revision=data_->model.revision;
            measured.after_total=data_->verification.score;measured.after_ua=data_->verification.ua_score;
            failed.progress.line=measured;task.line_stop=measured.stop;
            if(!add(failed.progress.attempts,1,err)||!add(task.attempts,1,err)){okay=false;break;}
            task.last_attempt=failed.progress.attempts;
            if(err.code==errc::resource_limit&&!caller.stop_requested()){
              data_->cursor.session.censored=true;data_->cursor.session.progress.stop=rs_local_session_stop::resource_limit;
              data_->cursor.session.tasks[size_t(index)].line_stop=rs_local_line_part_stop::work_limit;err={};
              if(automatic){if(!finish_rich(false,false))okay=false;break;}
              ++data_->cursor.session.progress.next_part;break;}
            okay=false;break;}
          {
          auto& after=data_->cursor.session;auto& task=after.tasks[size_t(index)];after.progress.line=measured;
          after.progress.line.after_total=data_->verification.score;after.progress.line.after_ua=data_->verification.ua_score;++task.line_rounds;task.line_stop=measured.stop;task.line_revision=data_->model.revision;
          if(!add(after.progress.attempts,1,err)||!add(after.progress.parts_visited,1,err)||!add(task.attempts,1,err)||
             !add(after.progress.loci_drawn,measured.loci,err)||!add(after.progress.grafts,measured.grafts,err)||!add(after.progress.new_contexts,measured.new_contexts,err)||!add(after.progress.collective_probes,1,err)||
             !add(after.progress.collective_refutations,measured.collective==rs_local_line_probe_result::uncensored_refutation,err)||
             !add(after.progress.collective_censors,measured.collective_unresolved,err)||!add(after.progress.fallback_probes,measured.fallback_probes,err)||
             !add(after.progress.fallback_completed,measured.fallback_completed,err)){okay=false;break;}
          task.last_attempt=after.progress.attempts;
          }
          if(measured.after_total<measured.before_total){
            auto policy=data_->cursor.session.progress.operation.family;const auto consumed=data_->cursor.acquisition.spent-entry;
            auto left=share(*data_,data_->cursor.session.tasks.size()-index,caller);left.work.max_work=consumed<legacy_cap?minimum(left.work.max_work,legacy_cap-consumed):0;
            policy.family.kernel=intersect(left,policy.family.kernel);rs_local_query_basis basis{};rs_local_query_metrics adopted{};
            auto outcome=rs_scaffold_outcome::unavailable;
            if(automatic&&!policy.family.kernel.work.max_work){
              fail(err,errc::resource_limit,key,"old adoption exhausted its reserved fair WORK slice");
            }else {
              if(!query_basis(basis,err)){okay=false;break;}
              outcome=query_selected_word(basis,policy,winner.data(),winner.size(),measured.after_total,measured.after_ua,adopted,err,caller);
            }
            measured.adopted=adopted.adopted;live_adopted|=adopted.adopted;measured.result_revision=data_->model.revision;
            if(outcome==rs_scaffold_outcome::unavailable){if(err.code==errc::resource_limit&&!caller.stop_requested()){
                measured.stop=rs_local_line_part_stop::work_limit;measured.after_total=data_->verification.score;measured.after_ua=data_->verification.ua_score;err={};}
              else{okay=false;break;}}
          }
          auto& after=data_->cursor.session;auto& task=after.tasks[size_t(index)];
          after.progress.line=measured;task.line_stop=measured.stop;task.line_revision=data_->model.revision;
          task.terminal=measured.stop==rs_local_line_part_stop::no_loci||
            measured.stop==rs_local_line_part_stop::draw_terminal||measured.stop==rs_local_line_part_stop::neighborhood_terminal;
          if(measured.collective_unresolved||measured.search_censored)after.censored=true;
          if(automatic){if(!finish_rich(task.terminal,measured.adopted))okay=false;break;}
          if(!measured.adopted){if(!task.terminal){after.censored=true;after.progress.stop=rs_local_session_stop::neighborhood_limit;}++after.progress.next_part;}
          break;
        }
        auto& r=data_->cursor.session;const auto count=r.tasks.size();uint64_t total{};
        if(!count||!checked_mul(count,r.progress.operation.starts,total)){okay=fail(err,errc::overflow,0,"session visit schedule overflows");break;}
        if(phase==rs_local_session_phase::enrichment&&r.enrichment_pass>=r.progress.operation.max_enrichment_passes){
          r.censored=true;r.progress.stop=rs_local_session_stop::enrichment_limit;
          r.split_end=r.tasks.size();r.progress.next_part=r.progress.next_start=0;r.pass_revision=data_->model.revision;
          r.pass_growth=r.pass_incomplete=false;r.progress.repartition_complete=false;
          r.progress.phase=rs_local_session_phase::repartition;break;
        }
        if(r.pass_visits>=total){
          if(phase==rs_local_session_phase::enrichment){
            if(!add(r.progress.enrichment_passes,1,err)||!add(r.enrichment_pass,1,err)){okay=false;break;}
            if(r.pass_growth&&r.enrichment_pass<r.progress.operation.max_enrichment_passes){
              r.pass_visits=0;r.pass_growth=r.pass_incomplete=false;break;
            }
            fresh_enriched=!r.pass_growth&&!r.pass_incomplete;
            if(!fresh_enriched){r.censored=true;r.progress.stop=rs_local_session_stop::enrichment_limit;}
            r.split_end=r.tasks.size();r.pass_revision=data_->model.revision;
            r.progress.repartition_complete=false;
            r.progress.phase=rs_local_session_phase::repartition;
          }else{
            fresh_parts=!r.pass_gain&&!r.pass_incomplete;
            if(!add(r.progress.part_rounds,1,err)){okay=false;break;}
            for(auto& task:r.tasks){if(!take(*data_,1,err,caller)){okay=false;break;}
              task.part_rounds=r.cycle+1;task.terminal=fresh_parts&&!task.retired;}
            r.progress.phase=rs_local_session_phase::family;
          }
          r.pass_visits=0;r.pass_growth=r.pass_gain=r.pass_incomplete=false;
          r.progress.next_part=r.progress.next_start=0;break;
        }
        const auto offset=r.progress.operation.seed%count,visit=r.pass_visits%count;
        const auto index=visit>=count-offset?visit-(count-offset):visit+offset;
        const auto start=r.pass_visits/count;const auto key=r.tasks[size_t(index)].key;
        r.progress.next_part=index;r.progress.next_start=start;
        auto allowed=share(*data_,total-r.pass_visits,caller);
        const auto quota=trial_share(*data_,before_trials.joint_trials,total-r.pass_visits);
        const auto entry=data_->cursor.acquisition.spent;uint64_t port{},cut{};
        if(!allowed.work.max_work||!quota){r.pass_incomplete=r.censored=true;
          r.progress.stop=quota?rs_local_session_stop::work_limit:rs_local_session_stop::trial_limit;++r.pass_visits;break;}
        if(!bind_part(*data_,key,port,cut,allowed.work.max_work,err,caller)){
          if(err.code==errc::resource_limit&&!caller.stop_requested()){r.pass_incomplete=r.censored=true;
            r.progress.stop=rs_local_session_stop::resource_limit;err={};++r.pass_visits;break;}
          okay=false;break;
        }
        if(port==none||cut==none){
          if(port==none&&!r.tasks[size_t(index)].retired){r.tasks[size_t(index)].retired=true;
            if(!add(r.progress.retired_parts,1,err)){okay=false;break;}}
          ++r.pass_visits;break;
        }
        if(!add(r.progress.attempts,1,err)||!add(r.progress.parts_visited,1,err)||
           !add(r.tasks[size_t(index)].attempts,1,err)){okay=false;break;}
        r.tasks[size_t(index)].last_attempt=r.progress.attempts;
        bool chain_complete{},growth{},adopted{},handled{};
        if(phase==rs_local_session_phase::enrichment&&!ordinary_unsupported){
          buffer<rs_local_enrichment_metrics> measured{*data_->budgets.controller,true};
          if(!measured.resize(1,err)){okay=false;break;}auto& m=measured[0];
          const auto selected=data_->cursor.session.progress.operation.ordinary.proposal_policy;
          const uint64_t passes=selected==rs_local_enrichment_proposal_policy::source_best?2:1;
          for(uint64_t pass=0;pass<passes&&!handled;++pass){
            const auto used=data_->cursor.acquisition.spent-entry;
            auto p=data_->cursor.session.progress.operation.ordinary;
            p.kernel=intersect(allowed,p.kernel);
            p.kernel.work.max_work=minimum(p.kernel.work.max_work,used<allowed.work.max_work?(allowed.work.max_work-used)/3:0);
            if(pass)p.proposal_policy=rs_local_enrichment_proposal_policy::all_pairs;
            if(!p.kernel.work.max_work){handled=true;break;}
            rs_local_query_basis basis{};if(!query_basis(basis,err)){okay=false;break;}
            if(data_->ordinary&&prepared_policy!=p.proposal_policy){rs_local_enrichment_metrics retired{};
              if(!discard_ordinary_enrichment(retired,err)){okay=false;break;}}
            if(!data_->ordinary&&!begin_ordinary_enrichment(basis,p,m,err,caller)){
              if(err.code==errc::unsupported){ordinary_unsupported=true;err={};break;}
              handled=true;if(err.code==errc::resource_limit&&!caller.stop_requested()){
                data_->cursor.session.censored=true;data_->cursor.session.progress.stop=rs_local_session_stop::resource_limit;err={};
              }else okay=false;
              break;
            }
            prepared_policy=p.proposal_policy;
            if(!query_basis(basis,err)){okay=false;break;}
            const auto consumed=data_->cursor.acquisition.spent-entry;
            p.kernel.work.max_work=minimum(data_->cursor.session.progress.operation.ordinary.kernel.work.max_work,
              consumed<allowed.work.max_work?(allowed.work.max_work-consumed)/2:0);
            if(!p.kernel.work.max_work){handled=true;break;}
            if(!enrich_prepared_part(basis,port,p,m,err,caller)){
              if(err.code==errc::unsupported){ordinary_unsupported=true;err={};break;}
              handled=true;if(err.code==errc::resource_limit&&!caller.stop_requested()){
                data_->cursor.session.censored=true;data_->cursor.session.progress.stop=rs_local_session_stop::resource_limit;err={};
              }else okay=false;
              break;
            }
            if(!add(data_->cursor.session.progress.new_contexts,m.new_contexts,err)){okay=false;break;}
            growth|=m.new_contexts!=0;
            if(growth){handled=true;break;}
            if(p.proposal_policy==rs_local_enrichment_proposal_policy::all_pairs){
              chain_complete=m.finished&&m.ordinary.complete;handled=true;
            }
            // A represented source-best winner is not structural closure:
            // the next pass uses the complete legacy proposal law.
          }
          if(!okay)break;
        }
        if(!handled){
          const auto paid=data_->cursor.acquisition.spent-entry;
          allowed.work.max_work=paid<allowed.work.max_work?allowed.work.max_work-paid:0;
          if(!allowed.work.max_work){handled=true;}
          else{
            if(data_->ordinary){rs_local_enrichment_metrics retired{};
              if(!discard_ordinary_enrichment(retired,err)){okay=false;break;}}
            buffer<rs_local_prepared_metrics> saved{*data_->budgets.controller,true};
            if(!saved.resize(1,err)){okay=false;break;}auto& last=saved[0];
            auto policy=data_->cursor.session.progress.operation.local;policy.kernel=intersect(allowed,policy.kernel);
            const auto task_entry=data_->cursor.acquisition.spent,trial_entry=before_trials.joint_trials;
            const auto prepared_before=data_->refinement.prepared.attempts;
            rs_local_prepared_start declaration{};
            if(start){
              uint64_t ordinal{};if(!checked_add(data_->refinement.prepared.attempts,1,ordinal)){okay=fail(err,errc::overflow,0,"session prepared ordinal exhausted");break;}
              declaration.kind=rs_local_refinement_seed_kind::perturbed;
              declaration.generator_seed=data_->cursor.session.progress.operation.seed+
                ordinal*uint64_t{0x9e3779b97f4a7c15ULL}+start*uint64_t{0xd1b54a32d192ed03ULL};
              declaration.generator_depth=data_->cursor.session.progress.operation.perturbation_depth;
            }
            rs_local_query_basis basis{};if(!query_basis(basis,err)){okay=false;break;}
            bool duplicate_only_complete{};
            auto prepared_stop=rs_local_session_stop::none;
            bool began=begin_prepared_refinement(basis,port,&declaration,1,policy,last,err,caller);
            for(uint64_t q=0;began&&data_->prepared&&!last.completed&&
                q<data_->cursor.session.progress.operation.max_quanta;++q){
              rs_local_trial_accounting now{};if(!inspect_trials(now,err)){began=false;break;}
              const auto used=now.joint_trials-trial_entry;
              if(used>=quota){prepared_stop=rs_local_session_stop::trial_limit;break;}
              const auto work_used=data_->cursor.acquisition.spent-task_entry;
              auto quantum=policy.kernel;quantum.work.max_work=work_used<policy.kernel.work.max_work?policy.kernel.work.max_work-work_used:0;
              if(!quantum.work.max_work){prepared_stop=rs_local_session_stop::work_limit;break;}
              if(!query_basis(basis,err)){began=false;break;}
              const auto outcome=advance_prepared_refinement(basis,
                rs_local_prepared_quantum{1,data_->cursor.session.progress.operation.spr_cuts,quota-used},quantum,last,err,caller);
              if(outcome==rs_local_refinement_outcome::unavailable){began=false;break;}
              if(!last.open)break;
              if(last.active_start<8&&(last.start[last.active_start].stop==rs_local_refinement_stop::trial_limit||
                  last.start[last.active_start].stop==rs_local_refinement_stop::work_limit||
                  last.start[last.active_start].stop==rs_local_refinement_stop::key_limit)){
                prepared_stop=prepared_censor(last);break;
              }
            }
            if(data_->prepared&&((began&&err.code==errc::none)||err.code==errc::resource_limit)&&!caller.stop_requested()){
              // A successful retained-prefix publication resets ERR. Preserve
              // the numerical refusal separately for an incomplete chain.
              if(err.code==errc::resource_limit&&prepared_stop==rs_local_session_stop::none){
                prepared_stop=prepared_censor(last);
                if(prepared_stop==rs_local_session_stop::neighborhood_limit)prepared_stop=rs_local_session_stop::resource_limit;
              }
              const auto admission=admit_prepared(last);
              if(admission==prepared_admission::publish){
                const auto used=data_->cursor.acquisition.spent-task_entry;auto publication=policy.kernel;
                publication.work.max_work=used<policy.kernel.work.max_work?policy.kernel.work.max_work-used:0;
                if(!publication.work.max_work){began=false;prepared_stop=rs_local_session_stop::work_limit;}
                else if(!query_basis(basis,err))began=false;
                else began=publish_prepared_refinement(basis,publication,last,err,caller)!=rs_local_refinement_outcome::unavailable;
              }else if(admission==prepared_admission::duplicate_only&&began&&err.code==errc::none){
                // All declared starts were exact duplicates before numerical
                // evaluation. There is no endpoint to publish or invent.
                duplicate_only_complete=true;
              }else if(admission==prepared_admission::invalid){
                began=false;fail(err,errc::invalid_graph,port,"session prepared endpoint status is inconsistent");
              }else{
                // Begin, a pre-seed cap or a yielded finite prefix may own no
                // complete endpoint. Close that paid prefix without exporting.
                began=false;
                if(prepared_stop==rs_local_session_stop::none)prepared_stop=prepared_censor(last);
                if(prepared_stop==rs_local_session_stop::neighborhood_limit&&err.code==errc::resource_limit)
                  prepared_stop=rs_local_session_stop::resource_limit;
              }
            }
            if(data_->prepared){const auto original=err;error cleanup{};rs_local_prepared_metrics retired{};
              if(!discard_prepared_refinement(retired,cleanup)){err=cleanup;okay=false;break;}
              last=retired;err=original;began=false;}
            handled=true;const bool published=last.published&&last.summary.last.ordinal>prepared_before;
            chain_complete=duplicate_only_complete||(began&&published&&complete_chain(last));adopted=published&&last.adopted;
            live_adopted|=adopted;
            const auto added=published?last.summary.last.new_contexts:0;growth=added!=0;
            if(!add(data_->cursor.session.progress.new_contexts,added,err)){okay=false;break;}
            if(!chain_complete&&prepared_stop!=rs_local_session_stop::none){
              data_->cursor.session.censored=true;data_->cursor.session.progress.stop=prepared_stop;
            }
            if(!began&&err.code!=errc::none){
              if(err.code==errc::resource_limit&&!caller.stop_requested()){
                data_->cursor.session.censored=true;
                data_->cursor.session.progress.stop=prepared_stop!=rs_local_session_stop::none?prepared_stop:rs_local_session_stop::resource_limit;
                err={};
              }else okay=false;
            }
          }
        }
        auto& after=data_->cursor.session;
        after.pass_growth|=growth||adopted;after.pass_gain|=adopted;after.pass_incomplete|=!chain_complete;
        if(!chain_complete&&!growth&&!adopted){after.censored=true;
          if(after.progress.stop==rs_local_session_stop::none)after.progress.stop=rs_local_session_stop::neighborhood_limit;}
        if(phase==rs_local_session_phase::enrichment&&!add(after.tasks[size_t(index)].enrichment_chains,1,err))okay=false;
        ++after.pass_visits;break;
      }
      case rs_local_session_phase::repartition:{
        auto& r=data_->cursor.session;
        if(!r.progress.operation.repartition_enabled){r.progress.phase=rs_local_session_phase::seams;break;}
        if(!r.split_end){
          r.split_end=r.tasks.size();r.progress.next_part=r.progress.next_start=0;r.pass_revision=data_->model.revision;
          r.pass_growth=r.pass_incomplete=false;r.progress.repartition_complete=false;break;
        }
        if(r.progress.next_part>=r.split_end){
          fresh_split=!r.pass_incomplete&&r.pass_revision==data_->model.revision;r.progress.next_part=0;
          const bool grew=r.pass_growth;r.split_end=0;r.pass_growth=r.pass_incomplete=false;
          r.progress.phase=grew?rs_local_session_phase::enrichment:rs_local_session_phase::seams;
          if(grew)r.pass_visits=0;
          break;
        }
        const auto index=r.progress.next_part,key=r.tasks[size_t(index)].key;
        auto cap=share(*data_,r.split_end-index,caller);
        const auto quota=trial_share(*data_,before_trials.joint_trials,r.split_end-index);
        const auto entry=data_->cursor.acquisition.spent;uint64_t port{},cut{};
        if(!cap.work.max_work||!quota){r.censored=r.pass_incomplete=true;r.progress.stop=quota?
          rs_local_session_stop::work_limit:rs_local_session_stop::trial_limit;++r.progress.next_part;break;}
        if(!bind_part(*data_,key,port,cut,cap.work.max_work,err,caller)){
          if(err.code==errc::resource_limit&&!caller.stop_requested()){r.censored=r.pass_incomplete=true;err={};++r.progress.next_part;break;}
          okay=false;break;
        }
        if(port==none||cut==none||data_->model.ports[size_t(port)].role!=rs_conditional_port_role::mandatory){++r.progress.next_part;break;}
        bool eligible=true;
        const auto pay=[&]() noexcept {
          if(data_->cursor.acquisition.spent-entry>=cap.work.max_work)
            return fail(err,errc::resource_limit,key,"session split eligibility exhausted its WORK share");
          return take(*data_,1,err,caller);
        };
        for(const auto& candidate:data_->model.ports){if(!pay()){okay=false;break;}
          if(r.progress.operation.repartition.family==rs_local_repartition_family::current_tree&&candidate.parent==port)eligible=false;}
        if(!okay&&err.code==errc::resource_limit&&!caller.stop_requested()){
          okay=true;r.censored=r.pass_incomplete=true;err={};++r.progress.next_part;break;}
        if(!okay)break;
        const auto* parent=data_->carrier().node(cut);
        const auto* partition=parent&&parent->partition_count==1?data_->carrier().partition(parent->partitions_begin):nullptr;
        eligible&=partition&&partition->slot_count==2;
        if(eligible)for(unsigned side=0;side<2;++side){
          if(!pay()){okay=false;break;}const auto* slot=data_->carrier().slot(partition->slots_begin+side);
          const auto* child=slot&&slot->alternative_count==1?data_->carrier().node(data_->carrier().alternative(slot->alternatives_begin)):nullptr;
          eligible&=child&&child->clade.count>=2&&child->clade.count>=data_->model.band.min_leaves&&child->clade.count<=data_->model.band.max_leaves;
        }
        if(!okay&&err.code==errc::resource_limit&&!caller.stop_requested()){
          okay=true;r.censored=r.pass_incomplete=true;err={};++r.progress.next_part;break;}
        if(!okay)break;
        if(!eligible){++r.progress.next_part;break;}
        if(data_->ordinary){rs_local_enrichment_metrics retired{};if(!discard_ordinary_enrichment(retired,err)){okay=false;break;}}
        auto p=r.progress.operation.repartition;p.kernel=intersect(cap,p.kernel);
        const auto used=data_->cursor.acquisition.spent-entry;
        p.kernel.work.max_work=minimum(p.kernel.work.max_work,used<cap.work.max_work?cap.work.max_work-used:0);
        if(!p.kernel.work.max_work){
          r.censored=r.pass_incomplete=true;r.progress.stop=rs_local_session_stop::work_limit;
          ++r.progress.next_part;break;
        }
        p.enrichment.kernel=intersect(p.kernel,p.enrichment.kernel);
        // The helper owns its two-child transaction, including its positive J
        // quota. No session task can borrow the later tasks' trial shares.
        p.max_trials=p.max_trials?minimum(p.max_trials,quota):quota;
        buffer<rs_local_repartition_metrics> saved{*data_->budgets.controller,true};
        if(!saved.resize(1,err)){okay=false;break;}auto& m=saved[0];
        rs_local_query_basis basis{};if(!query_basis(basis,err)){okay=false;break;}
        const bool applied=repartition_part_selected(basis,port,p,m,err,caller,true);
        auto& after=data_->cursor.session;
        rs_local_session_split_metrics split{};split.family=m.family;split.parent_key=key;
        split.input_revision=m.input_revision;split.result_revision=m.result_revision;split.work=m.work;
        split.trials=m.actual_trials;split.copy_bytes=m.copy_bytes;split.rich_child_work=m.rich_child_work;
        split.rich_child_objectives=m.rich_child_objectives;split.stop=m.stop;split.attempted=m.attempted;
        split.completed=m.completed;split.published=m.published;split.censored=m.attempted&&!m.completed;
        for(unsigned side=0;side<2;++side){split.child_members[side]=m.child[side].members;
          split.child_restriction_nodes[side]=m.child_restriction[side].nodes;split.child_restriction_edges[side]=m.child_restriction[side].edges;
          split.child_import_nodes[side]=m.child_import_nodes[side];split.child_import_edges[side]=m.child_import_edges[side];
          split.child_import_work[side]=m.child_import_work[side];split.child_import_copy_bytes[side]=m.child_import_copy_bytes[side];
          split.child_closed[side]=m.child[side].enriched&&m.child[side].zero_addition;
          split.child_restriction_completed[side]=m.child_restriction[side].completed;
          split.child_import_completed[side]=m.child_import_completed[side];}
        after.progress.split=split;data_->budgets.controller->note_copy(sizeof(split));
        if(m.attempted&&(!add(after.progress.split_queries,1,err)||!add(after.progress.split_completed,m.completed?1:0,err)||
            !add(after.progress.split_censors,split.censored?1:0,err)||!add(after.progress.split_publications,m.published?1:0,err)||
            !add(after.progress.split_work,m.work,err)||!add(after.progress.split_trials,m.actual_trials,err)||
            !add(after.progress.split_copy_bytes,m.copy_bytes,err))){okay=false;break;}
        live_adopted|=m.published&&m.score<m.before_total;
        if(!m.completed)after.pass_incomplete=true;
        if(applied&&m.published){
          if(!add(after.progress.splits,1,err)){okay=false;break;}
          after.pass_growth=true;
          for(const auto& child:m.child)if(!add(after.progress.new_contexts,child.added_contexts,err)){okay=false;break;}
        }else if(!applied){
          if((err.code==errc::resource_limit||err.code==errc::unsupported||err.code==errc::none)&&!caller.stop_requested()){
            after.censored=after.pass_incomplete=true;after.progress.stop=rs_local_session_stop::resource_limit;err={};
          }else okay=false;
        }
        ++after.progress.next_part;break;
      }
      case rs_local_session_phase::seams:{
        auto& r=data_->cursor.session;
        if(!r.progress.operation.seams_enabled){r.progress.phase=rs_local_session_phase::pools;break;}
        if(!data_->model.expressions.nodes.empty()){
          r.censored=true;r.progress.stop=rs_local_session_stop::neighborhood_limit;r.progress.phase=rs_local_session_phase::pools;break;}
        auto cap=share(*data_,0,caller);const auto quota=trial_share(*data_,before_trials.joint_trials,0);
        if(!cap.work.max_work||!quota){r.censored=true;r.progress.stop=quota?
          rs_local_session_stop::work_limit:rs_local_session_stop::trial_limit;r.progress.phase=rs_local_session_phase::pools;break;}
        if(data_->ordinary){rs_local_enrichment_metrics retired{};if(!discard_ordinary_enrichment(retired,err)){okay=false;break;}}
        buffer<uint64_t> atoms{*data_->budgets.controller,true};const auto entry=data_->cursor.acquisition.spent;
        if(!atom_cover(*data_,atoms,cap,err)){
          if(err.code==errc::resource_limit&&!caller.stop_requested()){r.censored=true;r.progress.stop=rs_local_session_stop::resource_limit;
            err={};r.progress.phase=rs_local_session_phase::pools;break;}
          okay=false;break;
        }
        if(atoms.size()<2){fresh_seam=true;r.progress.phase=rs_local_session_phase::pools;break;}
        // This dispatch always requests the whole universe. A smaller captured
        // staging extent censors this neighborhood before helper admission.
        if(data_->model.leaves>data_->cursor.policy.whole.max_leaves){
          r.censored=true;r.progress.placement_terminal=false;r.progress.stop=rs_local_session_stop::neighborhood_limit;
          r.progress.phase=rs_local_session_phase::pools;break;
        }
        auto p=r.progress.operation.seam;p.search.kernel=intersect(cap,p.search.kernel);
        const auto used=data_->cursor.acquisition.spent-entry;
        p.search.kernel.work.max_work=used<cap.work.max_work?cap.work.max_work-used:0;
        p.search.max_candidates=minimum(p.search.max_candidates,quota);
        buffer<rs_local_seam_round_metrics> saved{*data_->budgets.controller,true};
        if(!saved.resize(1,err)){okay=false;break;}auto& m=saved[0];
        rs_local_query_basis basis{};if(!query_basis(basis,err)){okay=false;break;}
        const auto outcome=p.search.kernel.work.max_work?sweep_seams(basis,
          {data_->carrier().root(),atoms.data(),atoms.size(),nullptr,0,true},p,m,err,caller):rs_scaffold_outcome::retained_incomplete;
        live_adopted|=m.adopted&&m.published;
        if(!add(data_->cursor.session.progress.seam_rounds,m.attempted?1:0,err)||
           !add(data_->cursor.session.progress.new_contexts,m.new_contexts,err)){okay=false;break;}
        fresh_seam=m.placement_terminal;
        if(!fresh_seam){data_->cursor.session.censored=true;data_->cursor.session.progress.stop=rs_local_session_stop::neighborhood_limit;}
        if(outcome==rs_scaffold_outcome::unavailable&&err.code!=errc::resource_limit)okay=false;
        else if(err.code==errc::resource_limit)err={};
        data_->cursor.session.progress.phase=rs_local_session_phase::pools;break;
      }
      case rs_local_session_phase::pools:{
        if(!data_->model.expressions.nodes.empty()){
          auto& r=data_->cursor.session;r.censored=true;r.progress.stop=rs_local_session_stop::pool_limit;
          r.progress.pool=rs_local_session_bracket{};r.progress.phase=rs_local_session_phase::parts;break;}
        auto& r=data_->cursor.session;auto cap=share(*data_,0,caller);
        const auto quota=trial_share(*data_,before_trials.joint_trials,0);
        if(!cap.work.max_work||quota<2){r.censored=true;r.progress.stop=quota>=2?
          rs_local_session_stop::work_limit:rs_local_session_stop::trial_limit;r.progress.phase=rs_local_session_phase::parts;break;}
        if(data_->ordinary){rs_local_enrichment_metrics retired{};if(!discard_ordinary_enrichment(retired,err)){okay=false;break;}}
        auto p=r.progress.operation.tuples;p.kernel=intersect(cap,p.kernel);
        p.max_candidates=minimum(p.max_candidates,quota);
        p.pool.max_displays=minimum(p.pool.max_displays,p.max_candidates-1);
        buffer<rs_local_rich_sweep_metrics> saved{*data_->budgets.controller,true};
        if(!saved.resize(1,err)){okay=false;break;}auto& m=saved[0];
        rs_local_query_basis basis{};if(!query_basis(basis,err)){okay=false;break;}
        const auto outcome=sweep_one_away(basis,p,m,err,caller);
        live_adopted|=m.adoption.adopted&&m.adoption.published;
        if(!add(data_->cursor.session.progress.copy_bytes,m.adoption.secondary.copy_bytes,err)){okay=false;break;}
        if(!add(data_->cursor.session.progress.pool_sweeps,m.attempted?1:0,err)){okay=false;break;}
        fresh_pool=m.one_away_optimal&&!m.adopted;
        if(!fresh_pool||!m.pools.all_ports_optimal||m.pools_truncated){data_->cursor.session.censored=true;
          data_->cursor.session.progress.stop=rs_local_session_stop::pool_limit;}
        // A pool envelope need not bound the retained incumbent, which may be
        // outside its inside-optimal member product. No synthetic bracket.
        data_->cursor.session.progress.pool=rs_local_session_bracket{};
        if(outcome==rs_scaffold_outcome::unavailable&&err.code!=errc::resource_limit)okay=false;
        else if(err.code==errc::resource_limit)err={};
        data_->cursor.session.progress.phase=rs_local_session_phase::parts;break;
      }
      case rs_local_session_phase::family:{
        auto& r=data_->cursor.session;
        if(!data_->model.expressions.nodes.empty()){
          auto cap=share(*data_,0,caller);const auto quota=trial_share(*data_,before_trials.joint_trials,0);
          rs_local_session_whole_metrics record{};record.input_revision=record.result_revision=data_->model.revision;
          record.before_total=record.after_total=data_->verification.score;
          if(!cap.work.max_work||!quota){
            record.censored=true;record.stop=quota?rs_local_session_rich_stop::work_limit:rs_local_session_rich_stop::trial_limit;
            r.progress.whole=record;data_->budgets.controller->note_copy(sizeof(record));r.censored=true;
            r.progress.stop=quota?rs_local_session_stop::work_limit:rs_local_session_stop::trial_limit;
            r.progress.phase=rs_local_session_phase::bracket;break;
          }
          if(data_->ordinary){rs_local_enrichment_metrics retired{};if(!discard_ordinary_enrichment(retired,err)){okay=false;break;}}
          auto p=r.progress.operation.rich;p.kernel=intersect(intersect(cap,p.kernel),r.progress.operation.family.family.kernel);
          p.max_prefixes=minimum(p.max_prefixes,r.progress.operation.family.max_prefixes);
          p.max_objectives=minimum(p.max_objectives,quota);
          rs_local_query_basis basis{};if(!query_basis(basis,err)){okay=false;break;}
          rs_local_induced_optimize_metrics m{};const bool finished=query_rich_whole_selected(basis,p,m,err,caller,true);
          auto& after=data_->cursor.session;
          record.input_revision=m.input_revision;record.result_revision=m.result_revision;record.members=m.members;
          record.nodes=m.restriction.nodes;record.edges=m.restriction.edges;record.work=m.work;record.objectives=m.actual_objectives;
          record.prefixes=m.search.prefixes;record.before_total=m.before_total;record.after_total=m.score;
          record.candidate_available=m.search.candidate_available&&m.candidate_verified;
          record.candidate_total=record.candidate_available?m.search.candidate_total:0;
          record.stop=rich_stop(m.stop);record.attempted=m.attempted;record.finished=finished&&m.finished;
          record.completed=record.finished&&m.completed;record.optimal=record.completed&&m.search.optimal;
          record.adopted=m.adopted;record.censored=m.attempted&&(!record.completed||m.search_censored);
          after.progress.whole=record;data_->budgets.controller->note_copy(sizeof(record));live_adopted|=record.adopted;
          if(record.attempted&&(!add(after.progress.whole_queries,1,err)||!add(after.progress.whole_completed,record.completed?1:0,err)||
              !add(after.progress.whole_censors,record.censored?1:0,err)||!add(after.progress.whole_adoptions,record.adopted?1:0,err)||
              !add(after.progress.whole_work,record.work,err)||!add(after.progress.whole_objectives,record.objectives,err))){okay=false;break;}
          if(record.censored){after.censored=true;after.progress.stop=record.stop==rs_local_session_rich_stop::prefix_limit?
            rs_local_session_stop::prefix_limit:rs_local_session_stop::resource_limit;}
          if(!finished){if((err.code==errc::resource_limit||err.code==errc::unsupported)&&!caller.stop_requested()){
              after.censored=true;err={};}else okay=false;}
          after.progress.phase=rs_local_session_phase::bracket;break;
        }
        if(!r.progress.operation.joint_search){r.progress.phase=rs_local_session_phase::bracket;break;}
        auto cap=share(*data_,0,caller);
        if(!cap.work.max_work){r.censored=true;r.progress.stop=rs_local_session_stop::work_limit;
          r.progress.phase=rs_local_session_phase::bracket;break;}
        if(data_->ordinary){rs_local_enrichment_metrics retired{};if(!discard_ordinary_enrichment(retired,err)){okay=false;break;}}
        auto p=r.progress.operation.family;p.family.kernel=intersect(cap,p.family.kernel);
        buffer<rs_local_query_metrics> saved{*data_->budgets.controller,true};
        if(!saved.resize(1,err)){okay=false;break;}auto& m=saved[0];
        rs_local_query_basis basis{};if(!query_basis(basis,err)){okay=false;break;}
        const auto outcome=query_and_adopt(basis,p,m,err,caller);
        live_adopted|=m.adopted&&m.published;
        if(!add(data_->cursor.session.progress.copy_bytes,m.secondary.copy_bytes,err)){okay=false;break;}
        if(!add(data_->cursor.session.progress.family_queries,m.attempted?1:0,err)){okay=false;break;}
        if(outcome!=rs_scaffold_outcome::complete){data_->cursor.session.censored=true;
          data_->cursor.session.progress.stop=rs_local_session_stop::prefix_limit;}
        if(outcome==rs_scaffold_outcome::unavailable&&err.code!=errc::resource_limit)okay=false;
        else if(err.code==errc::resource_limit)err={};
        data_->cursor.session.progress.phase=rs_local_session_phase::bracket;break;
      }
      case rs_local_session_phase::bracket:{
        auto& r=data_->cursor.session;
        if(data_->ordinary){rs_local_enrichment_metrics retired{};if(!discard_ordinary_enrichment(retired,err)){okay=false;break;}}
        auto cap=share(*data_,0,caller);rs_local_session_bracket bracket{};
        const bool verified=cap.work.max_work&&full_bracket(*data_,cap,bracket,err);
        if(verified){r.progress.grammar=bracket;fresh_identity=true;}
        else if((err.code==errc::resource_limit||err.code==errc::none)&&!caller.stop_requested()){
          r.censored=true;r.progress.stop=rs_local_session_stop::work_limit;err={};
        }else{okay=false;break;}
        const bool automatic=r.progress.operation.profile==rs_local_session_profile::full_line&&
          r.progress.operation.full_line_language==rs_local_full_line_language::induced_rich;
        bool rich_terminal=true;
        if(automatic)for(const auto& task:r.tasks)if(!task.retired&&
            data_->cursor.part_keys[size_t(task.key)].count>=2&&
            data_->cursor.part_keys[size_t(task.key)].count!=data_->cursor.original_leaves&&
            task.rich_refuted_revision!=data_->model.revision)rich_terminal=false;
        const bool terminal=verified&&!r.censored&&rich_terminal&&r.progress.enriched&&
          (!r.progress.operation.repartition_enabled||(r.progress.repartition_complete&&r.pass_revision==data_->model.revision))&&
          (!r.progress.operation.seams_enabled||r.progress.placement_terminal)&&
          r.progress.pool_one_away_terminal&&r.progress.parts_terminal;
        if(terminal){r.progress.completed=true;r.progress.active=false;
          r.progress.phase=rs_local_session_phase::complete;r.progress.stop=rs_local_session_stop::complete;
          r.progress.completion=rs_local_session_completion::scoped_schedule;
          if(r.progress.operation.profile==rs_local_session_profile::full_line){
            bool neighborhood=true;for(const auto& task:r.tasks)if(!task.retired&&data_->cursor.part_keys[size_t(task.key)].count!=data_->cursor.original_leaves&&
                (task.line_revision!=data_->model.revision||task.line_stop!=rs_local_line_part_stop::neighborhood_terminal))neighborhood=false;
            r.progress.completion=automatic?(neighborhood?rs_local_session_completion::full_line_rich_neighborhood:
              rs_local_session_completion::full_line_rich_schedule):(neighborhood?rs_local_session_completion::full_line_neighborhood:
              rs_local_session_completion::full_line_schedule);}}
        else if(r.cycle+1<r.progress.operation.max_part_rounds){
          ++r.cycle;r.enrichment_pass=r.pass_visits=0;r.pass_growth=r.pass_gain=r.pass_incomplete=false;
          r.censored=r.cycle_changed=false;r.progress.stop=rs_local_session_stop::none;
          r.progress.phase=rs_local_session_phase::enrichment;
        }else{r.progress.active=false;r.progress.completed=false;r.progress.phase=rs_local_session_phase::stopped;
          if(r.progress.stop==rs_local_session_stop::none)r.progress.stop=rs_local_session_stop::round_limit;}
        break;
      }
      default:okay=fail(err,errc::invalid_graph,uint64_t(phase),"session phase is unavailable");break;
    }
    // A helper can replace the entire domain state. Reacquire every reference.
    auto& s=*data_;auto& r=s.cursor.session;
    if(s.model.revision!=old_revision){
      r.progress.completion=rs_local_session_completion::none;
      r.progress.grammar.lower_available=r.progress.pool.lower_available=
        r.progress.grammar.upper_verified=r.progress.pool.upper_verified=false;r.progress.identity_verified=false;
      r.progress.enriched=r.progress.repartition_complete=r.progress.placement_terminal=
        r.progress.pool_one_away_terminal=r.progress.parts_terminal=false;
      r.cycle_changed=true;
    }
    r.progress.enriched|=fresh_enriched;r.progress.repartition_complete|=fresh_split;
    r.progress.placement_terminal|=fresh_seam;r.progress.pool_one_away_terminal|=fresh_pool;
    r.progress.parts_terminal|=fresh_parts;r.progress.identity_verified|=fresh_identity;
    rs_local_domain_access::refresh(s);
    if(live_adopted&&!add(r.progress.adoptions,1,err))okay=false;
    rs_local_trial_accounting after_trials{};error observed{};
    if(!inspect_trials(after_trials,observed)||s.cursor.acquisition.spent<r.work_entry||after_trials.joint_trials<r.trial_entry){
      if(err.code==errc::none)err=observed.code==errc::none?error{errc::invalid_graph,0,"session paid history moved backwards"}:observed;
      okay=false;break;}
    r.progress.work=s.cursor.acquisition.spent-r.work_entry;r.progress.trials=after_trials.joint_trials-r.trial_entry;
    r.progress.revision=s.model.revision;
    if(!add(r.progress.steps,1,err)||(okay&&!synchronize(s,err,caller)))okay=false;
    r.progress.work=s.cursor.acquisition.spent-r.work_entry;
    if(r.progress.work>r.progress.work_limit||r.progress.trials>r.progress.trial_limit)
      okay=fail(err,errc::overflow,0,"session helper exceeded its captured allowance");
    if(!okay||caller.stop_requested()){cancelled=caller.stop_requested();break;}
  }
  if(data_->ordinary){rs_local_enrichment_metrics retired{};const auto original=err;error cleanup{};
    if(!discard_ordinary_enrichment(retired,cleanup)){err=cleanup;okay=false;}else err=original;}
  auto& r=data_->cursor.session;
  cancelled|=caller.stop_requested();
  r.progress.work=data_->cursor.acquisition.spent-r.work_entry;
  rs_local_trial_accounting final_trials{};error observed{};
  if(!inspect_trials(final_trials,observed)||final_trials.joint_trials<r.trial_entry){
    if(err.code==errc::none)err=observed.code==errc::none?error{errc::invalid_graph,0,"session final trials moved backwards"}:observed;
    okay=false;}
  else r.progress.trials=final_trials.joint_trials-r.trial_entry;
  if(!copied.finish(r.progress.copy_bytes,err))okay=false;
  if(!okay&&!cancelled){r.progress.active=false;r.progress.completed=false;r.progress.phase=rs_local_session_phase::stopped;
    r.progress.stop=err.code==errc::resource_limit?rs_local_session_stop::resource_limit:rs_local_session_stop::invalid;}
  expose(*data_,report,attempted);report.cancelled=cancelled;
  if(cancelled)report.stop=rs_local_session_stop::cancelled;
  else if(report.active&&report.stop==rs_local_session_stop::none)report.stop=rs_local_session_stop::step_limit;
  if(!okay&&!cancelled)return rs_scaffold_outcome::unavailable;
  return report.completed?rs_scaffold_outcome::complete:rs_scaffold_outcome::retained_incomplete;
}
bool rs_local_domain::inspect_session_used_locus_count(uint64_t& out,error& err) const noexcept {
  err={};
  if(!data_)return fail(err,errc::invalid_graph,0,"session USED history needs a ready domain");
  const auto& session=data_->cursor.session;
  if(!session.initialized||session.progress.operation.profile!=rs_local_session_profile::full_line)
    return fail(err,errc::unsupported,0,"session USED history needs a retained full-line policy");
  out=session.used_loci.size();return true;
}
bool rs_local_domain::inspect_session_used_locus(uint64_t index,rs_local_session_used_locus& out,error& err) const noexcept {
  err={};
  if(!data_)return fail(err,errc::invalid_graph,0,"session USED history needs a ready domain");
  const auto& session=data_->cursor.session;
  if(!session.initialized||session.progress.operation.profile!=rs_local_session_profile::full_line)
    return fail(err,errc::unsupported,0,"session USED history needs a retained full-line policy");
  if(index>=session.used_loci.size())return fail(err,errc::invalid_graph,index,"session USED locus is absent");
  const auto& row=session.used_loci[size_t(index)];
  if(row.first>session.used_members.size()||row.count>session.used_members.size()-row.first)
    return fail(err,errc::invalid_graph,index,"session USED member span is invalid");
  out={row.part_key,row.revision,row.count};return true;
}
bool rs_local_domain::inspect_session_used_locus_member(uint64_t locus,uint64_t ordinal,uint64_t& out,error& err) const noexcept {
  err={};
  if(!data_)return fail(err,errc::invalid_graph,0,"session USED history needs a ready domain");
  const auto& session=data_->cursor.session;
  if(!session.initialized||session.progress.operation.profile!=rs_local_session_profile::full_line)
    return fail(err,errc::unsupported,0,"session USED history needs a retained full-line policy");
  if(locus>=session.used_loci.size())return fail(err,errc::invalid_graph,locus,"session USED locus is absent");
  const auto& row=session.used_loci[size_t(locus)];
  if(row.first>session.used_members.size()||row.count>session.used_members.size()-row.first)
    return fail(err,errc::invalid_graph,locus,"session USED member span is invalid");
  if(ordinal>=row.count)return fail(err,errc::invalid_graph,ordinal,"session USED member is absent");
  out=session.used_members[size_t(row.first+ordinal)];return true;
}
} // namespace ogi_phylo
