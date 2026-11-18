#include "rs_local_line_internal.hpp"
#include "rs_local_endpoint_context_internal.hpp"
#include "rs_local_endpoint_stage_internal.hpp"
#include "rs_local_contributor_search.hpp"
#include "rs_local_contributor_stage.hpp"
namespace ogi_phylo {
namespace {
namespace local=rs_local_contributor_detail;
namespace conditional=rs_conditional_chart_detail;
constexpr uint64_t none=__UINT64_MAX__;
bool add(uint64_t& n,uint64_t amount,error& err) noexcept {
  return checked_add(n,amount,n)||fail(err,errc::overflow,amount,"part loop accounting overflows");
}
template<class S> struct line_operation {
  S& s;rs_context_limits kernel;uint64_t entry{},limit{},trial_quota{},trials{};
  rs_local_line_round_metrics& report;error& err;
  rs_context_limits remaining(uint64_t denominator=1) const noexcept {
    auto out=kernel;const auto used=s.cursor.acquisition.spent-entry;
    out.work.max_work=used<=limit?(limit-used)/denominator:0;return out;
  }
  bool absorb(uint64_t n,bool cancelled=false) noexcept {
    if(cancelled)report.stop=rs_local_line_part_stop::cancelled;
    return n<=remaining().work.max_work?s.cursor.absorb(local::work_role::acquisition,n,err):
      fail(err,errc::overflow,n,"part loop exceeded its WORK allowance");
  }
  bool take(uint64_t count=1) noexcept {
    uint64_t paid{};bool cancelled{};const auto cap=remaining();local::meter work{cap,paid,cancelled,err};
    const bool okay=work.take(count);return absorb(paid,cancelled)&&okay;
  }
  bool objective_trials(uint64_t n) noexcept {
    if(n>trial_quota-trials)return fail(err,errc::overflow,n,"part loop exceeded its held joint trials");
    if(!absorb(1)||!add(s.refinement.acquisition_trials,n,err))return false;
    trials+=n;s.budgets.controller->note_copy(sizeof(uint64_t));return true;
  }
};
template<class O> bool exact_cut(const rs_fold& carrier,ogi::span<const uint64_t> members,
    uint64_t& found,O& op) noexcept {
  found=none;
  for(uint64_t id=0;id<carrier.node_count();++id){
    if(!op.take())return false;
    const auto* node=carrier.node(id);if(!node||node->clade.count!=members.size())continue;
    auto cursor=carrier.begin_clade(id);uint64_t leaf{};bool same=true;
    for(const auto member:members){if(!op.take())return false;
      if(!carrier.next_clade(cursor,leaf)||leaf!=member){same=false;break;}}
    if(same){if(found!=none)return fail(op.err,errc::invalid_graph,id,"part loop exact clade is ambiguous");found=id;}
  }
  return true;
}
template<class O> bool contains(ogi::span<const uint64_t> outer,ogi::span<const uint64_t> inner,
    bool& yes,O& op) noexcept {
  yes=false;size_t i{};
  for(const auto member:inner){
    while(i<outer.size()&&outer[i]<member){if(!op.take())return false;++i;}
    if(!op.take())return false;
    if(i==outer.size()||outer[i]!=member)return true;
  }
  yes=true;return true;
}
template<class O> bool append_members(const rs_fold& carrier,uint64_t cut,buffer<uint64_t>& members,
    local::range& range,O& op) noexcept {
  const auto* node=carrier.node(cut);if(!node)return fail(op.err,errc::invalid_graph,cut,"part loop locus disappeared");
  range={members.size(),node->clade.count};auto cursor=carrier.begin_clade(cut);uint64_t member{};
  for(uint64_t i=0;i<range.count;++i){if(!op.take()||!carrier.next_clade(cursor,member)||!members.push(member,op.err))
      return op.err.code!=errc::none?false:fail(op.err,errc::invalid_graph,cut,"part loop members ended early");
    op.s.budgets.controller->note_copy(sizeof(uint64_t));}
  return true;
}
// Member/role identity survives optional retirement and storage compaction.
template<class O> bool exact_port(const local::values& model,ogi::span<const uint64_t> members,
    rs_conditional_port_role role,uint64_t& found,O& op) noexcept {
  found=none;
  for(size_t p=0;p<model.ports.size();++p){
    if(!op.take())return false;
    const auto& row=model.ports[p];if(row.role!=role||row.members.count!=members.size())continue;
    ogi::span<const uint64_t> actual{};if(!local::member_view(model,row.members,actual,op.err))return false;
    bool same=true;for(size_t i=0;i<members.size();++i){if(!op.take())return false;if(actual[i]!=members[i]){same=false;break;}}
    if(same){if(found!=none)return fail(op.err,errc::invalid_graph,p,"part loop PLAN member identity is ambiguous");found=p;}
  }
  return true;
}
// Carrier-only identities may omit inactive childless optional definitions.
// Small unions may retain only this subset; they cannot reintroduce definitions
// removed by the collective, and every mandatory member identity must survive.
template<class O> bool within_plan(const local::values& expected,const local::values& actual,O& op) noexcept {
  if(!op.take())return false;
  if(actual.ports.size()>expected.ports.size())return fail(op.err,errc::invalid_graph,0,"fallback introduced a definition outside the final PLAN");
  for(const auto& row:actual.ports){
    ogi::span<const uint64_t> members{};uint64_t found{};
    if(!local::member_view(actual,row.members,members,op.err)||!exact_port(expected,members,row.role,found,op))return false;
    if(found==none)return fail(op.err,errc::invalid_graph,0,"fallback reintroduced a retired PLAN definition");
  }
  for(const auto& row:expected.ports)if(row.role==rs_conditional_port_role::mandatory){
    ogi::span<const uint64_t> members{};uint64_t found{};
    if(!local::member_view(expected,row.members,members,op.err)||!exact_port(actual,members,row.role,found,op))return false;
    if(found==none)return fail(op.err,errc::invalid_graph,0,"fallback lost a mandatory PLAN definition");
  }
  return true;
}
template<class O> bool input_changes(const local::values& source,const buffer<uint64_t>& changed,
    buffer<uint64_t>& input_ports,O& op) noexcept {
  for(const auto port:changed){
    if(!op.take())return false;
    if(port>=source.ports.size())return fail(op.err,errc::invalid_graph,port,"staged change is outside its INPUT PLAN");
    const auto& row=source.ports[size_t(port)];ogi::span<const uint64_t> members{};uint64_t input{};
    if(!local::member_view(source,row.members,members,op.err)||!exact_port(op.s.model,members,row.role,input,op))return false;
    if(input==none)return fail(op.err,errc::invalid_graph,port,"staged change has no frozen INPUT member identity");
    bool seen{};for(const auto old:input_ports){if(!op.take())return false;if(old==input){seen=true;break;}}
    if(!seen){if(!op.take()||!input_ports.push(input,op.err))return false;op.s.budgets.controller->note_copy(sizeof(uint64_t));}
  }
  return true;
}

}
bool rs_local_domain_access::line_round(rs_local_domain::state& s,uint64_t key,uint64_t port,uint64_t cut,
    rs_context_limits kernel,uint64_t trial_quota,buffer<rs_conditional_chart_choice>& winner,
    rs_local_line_round_metrics& report,error& err) noexcept {
  report={};winner.clear();report.attempted=true;report.part_key=key;
  if(key>=s.cursor.session.tasks.size())return fail(err,errc::invalid_graph,key,"part loop epoch key is absent");
  report.ordinal=s.cursor.session.tasks[size_t(key)].line_rounds+1;
  report.input_revision=report.result_revision=s.model.revision;
  report.before_total=report.after_total=s.verification.score;report.before_ua=report.after_ua=s.verification.ua_score;
  report.initial_rng=report.next_rng=s.cursor.session.line_rng;
  const auto options=s.cursor.session.progress.operation;
  line_operation op{s,kernel,s.cursor.acquisition.spent,
    s.cursor.remaining(local::work_role::acquisition,kernel.work.max_work),trial_quota,0,report,err};
  if(!trial_quota){report.stop=rs_local_line_part_stop::trial_limit;return true;}
  if(port>=s.model.ports.size()||cut==none||key>=s.cursor.session.tasks.size())
    return fail(err,errc::invalid_graph,key,"part loop current part binding is absent");
  ogi::span<const uint64_t> part_members{};
  if(!local::member_view(s.model,s.model.ports[size_t(port)].members,part_members,err))return false;
  const auto part_role=s.model.ports[size_t(port)].role;
  const auto probe=[&](const local::values& model,buffer<rs_conditional_chart_choice>& word,
      local::line_probe_metrics& measured,uint64_t divisor=1) noexcept {
    uint64_t root{};if(!exact_port(model,part_members,part_role,root,op))return false;
    if(root==none)return fail(err,errc::invalid_graph,key,"part probe lost its frozen INPUT member identity");
    auto policy=options.family;policy.family.kernel=op.remaining(divisor);
    const bool searched=local::line_probe(model,s.carrier(),root,s.budgets,s.output,1-s.active,policy,word,measured,err);
    if(!op.absorb(measured.work,measured.cancelled)||!add(report.temporary_copy_bytes,measured.copy_bytes,err))return false;
    if(!searched&&err.code==errc::resource_limit&&!kernel.cancellation.stop_requested()){
      measured.censored=true;err={};return true;}
    return searched;
  };
  // Cash is the represented, freshly whole-verified current witness. The rich
  // grammar may already contain a better recombination; its optimum is queried
  // after the frozen-context grafts have been accumulated.
  buffer<uint64_t> selectors{*s.budgets.controller,true};
  if(!op.take()||!selectors.resize(s.model.ports.size(),err))return false;
  for(auto& selector:selectors){if(!op.take())return false;selector=0;s.budgets.controller->note_copy(sizeof(uint64_t));}
  {
    conditional::coherent_query numerical{*s.budgets.local_owner,*s.budgets.scratch};
    conditional::coherent_query_metrics measured{};
    const bool initialized=numerical.initialize(s.language,op.remaining(4),measured,err);
    if(!op.absorb(measured.work,measured.cancelled)||!initialized)return false;
    measured={};const bool selected=numerical.canonical(selectors.data(),selectors.size(),winner,op.remaining(4),measured,err);
    if(!op.absorb(measured.work,measured.cancelled)||!selected)return false;
  }
  bool reached{};for(const auto& choice:winner){if(!op.take())return false;reached|=choice.port==port;}
  if(!reached)return fail(err,errc::invalid_graph,port,"part cash identity does not reach the requested part");
  rs_conditional_chart_query_metrics identity{};bool verified{};
  {rs_fold witness;auto output=s.output;output.memory=s.active?s.budgets.primary:s.budgets.alternate;
    verified=s.language.display(winner.data(),winner.size(),witness,output,*s.budgets.scratch,op.remaining(4),identity,err);}
  if(!op.absorb(identity.work,identity.cancelled)||!verified)return false;
  if(!identity.verified||identity.total!=s.verification.score||identity.ua!=s.verification.ua_score)
    return fail(err,errc::invalid_graph,port,"part cash identity differs from its current witness");
  report.cash_verified=true;winner.clear();
  local::values accumulated{*s.budgets.domain};local::metrics cloned{};
  const bool copied=local::copy(accumulated,s.model,op.remaining(),cloned,err);
  if(!op.absorb(cloned.work,cloned.cancelled)||!copied)return false;
  buffer<uint64_t> excluded_members{*s.budgets.controller,true},pending_members{*s.budgets.controller,true};
  buffer<local::range> excluded{*s.budgets.controller,true},pending{*s.budgets.controller,true};
  buffer<uint64_t> protection{*s.budgets.controller,true};
  buffer<rs_locus_member_view> views{*s.budgets.controller,true};
  for(uint64_t id=0;id<s.carrier().node_count();++id){
    if(!op.take())return false;
    const auto* node=s.carrier().node(id);
    if(!node||!node->partition_count||node->clade.count<options.locus_min_leaves||node->clade.count>options.locus_max_leaves)continue;
    const auto first=excluded_members.size();local::range members{};
    if(!append_members(s.carrier(),id,excluded_members,members,op))return false;
    bool inside{};if(!contains(part_members,{excluded_members.data()+size_t(members.first),size_t(members.count)},inside,op))return false;
    if(!inside||members.count==part_members.size()){
      if(!op.take()||!excluded.push(members,err))return false;s.budgets.controller->note_copy(sizeof(members));
    }else while(excluded_members.size()>first)excluded_members.pop();
  }
  const auto protect=[&](local::range members) noexcept {
    ogi::span<const uint64_t> exact{};uint64_t bound{};
    if(!local::member_view(s.model,members,exact,err)||!exact_cut(s.carrier(),exact,bound,op))return false;
    if(bound==none)return fail(err,errc::invalid_graph,key,"part loop required protection is absent");
    for(const auto old:protection){if(!op.take())return false;if(old==bound)return true;}
    if(!op.take()||!protection.push(bound,err))return false;s.budgets.controller->note_copy(sizeof(uint64_t));return true;
  };
  if(!protect(s.model.primary))return false;
  for(const auto members:s.model.protected_members)if(!protect(members))return false;
  for(const auto& p:s.model.ports)if(p.role==rs_conditional_port_role::mandatory&&!protect(p.members))return false;
  rs_locus_selection_index index{*s.budgets.scratch};rs_locus_selection_index_metrics indexed{};
  const bool indexed_ok=index.initialize_whole(s.carrier(),options.locus_min_leaves,options.locus_max_leaves,
    options.locus_max_leaves,s.cursor.policy.search.local.max_nodes,op.remaining(2),indexed,err);
  if(!op.absorb(indexed.work,indexed.cancelled)||!indexed_ok)return false;
  local::endpoint saved[]{local::endpoint{*s.budgets.controller},local::endpoint{*s.budgets.controller},
    local::endpoint{*s.budgets.controller},local::endpoint{*s.budgets.controller},local::endpoint{*s.budgets.controller},
    local::endpoint{*s.budgets.controller},local::endpoint{*s.budgets.controller},local::endpoint{*s.budgets.controller}};
  uint64_t graft_cuts[8]{},rng=s.cursor.session.line_rng;
  uint64_t admitted_contexts{},retired_ports{},retired_contexts{};
  buffer<uint64_t> changed_input_ports{*s.budgets.controller,true};
  bool changed{},no_loci{};
  const auto stage=[&](const local::values& model,uint64_t locus,const local::endpoint& endpoint,local::values& out,
      buffer<uint64_t>& ports,bool& outside,local::endpoint_stage_metrics& measured) noexcept {
    struct bridge {decltype(op)& operation;};bridge context{op};
    const local::endpoint_stage_control control{&context,[](void* raw) noexcept {
      return static_cast<bridge*>(raw)->operation.remaining();
    },[](void* raw,uint64_t work,bool cancelled) noexcept {
      return static_cast<bridge*>(raw)->operation.absorb(work,cancelled);
    },nullptr};
    return local::stage_endpoint(model,s.carrier(),locus,endpoint,out,*s.budgets.scratch,ports,outside,control,measured,err);
  };
  for(uint64_t draw=0;draw<options.loci_per_round;++draw){
    const auto prior_rows=pending.size(),prior_members=pending_members.size(),prior_loci=report.loci,
      prior_strict=report.strict_grafts,prior_rng=report.next_rng,prior_changes=changed_input_ports.size();
    if(kernel.cancellation.stop_requested())return fail(err,errc::resource_limit,0,"part loop cancelled");
    if(op.trials>=trial_quota){report.search_censored=true;report.stop=rs_local_line_part_stop::trial_limit;break;}
    const bool locus_completed=[&]() noexcept {
      views.clear();
      const auto append_view=[&](const uint64_t* data,size_t count) noexcept {
        if(!op.take()||!views.push({data,count},err))return false;s.budgets.controller->note_copy(sizeof(rs_locus_member_view));return true;
      };
      for(const auto r:excluded)if(!append_view(excluded_members.data()+size_t(r.first),size_t(r.count)))return false;
      for(const auto& r:s.cursor.session.used_loci)if(r.part_key==key)
        if(!append_view(s.cursor.session.used_members.data()+size_t(r.first),size_t(r.count)))return false;
      for(const auto r:pending)if(!append_view(pending_members.data()+size_t(r.first),size_t(r.count)))return false;
      rs_locus_selection_metrics selected{};
      const bool selected_ok=index.select_unseen(rng,views.data(),views.size(),op.remaining(2),selected,err);
      if(!op.absorb(selected.work,selected.cancelled)||!selected_ok)return false;
      if(selected.no_eligible){no_loci=true;return true;}
      const auto locus=selected.selected_cut;
      rs_context context;rs_local_endpoint_detail::context_profile profile{*s.budgets.context};rs_context_metrics contextual{};
      const bool bounded=profile.initialize(context,s.carrier(),locus,*s.budgets.context,*s.budgets.scratch,
        op.remaining(2),contextual,err);
      if(!op.absorb(contextual.work,contextual.cancelled)||!bounded)return false;
      rs_context_metrics baseline{};if(!context.inspect(baseline,err))return false;
      report.restart0_baseline=baseline.identity_total;
      if(baseline.identity_total!=s.verification.score||baseline.baseline_ua!=s.verification.ua_score)
        return fail(err,errc::invalid_graph,locus,"part search restart0 differs from its own verified context");
      auto search=s.cursor.policy.search;search.starts=options.starts;
      search.local.kernel=op.remaining(2);search.local.max_trials=trial_quota-op.trials;
      rs_local_spr problem;rs_local_spr_preparation_metrics prepared{};
      const bool ready=problem.initialize_protected(context,protection.data(),protection.size(),*s.budgets.local_owner,
        *s.budgets.scratch,search.local,prepared,err);
      if(!op.absorb(prepared.work,prepared.cancelled)||!ready)return false;
      rs_locus_trajectory_detail::seed_witness seed{};bool reused{};
      if(!op.take()||!seed.source.share_from(s.carrier(),err))return false;seed.verification=s.verification;
      s.budgets.controller->note_copy(sizeof(rs_score_metrics)+sizeof(rs_fold));
      local::collection endpoints{*s.budgets.controller};rs_local_spr_search_metrics searched{};
      search.local.kernel=op.remaining(2);
      if(search.local.kernel.work.max_work) --search.local.kernel.work.max_work;
      const auto outcome=rs_locus_trajectory_detail::access::multistart_structural(problem,rng,*s.budgets.controller,
        search,endpoints,searched,err,&seed,reused,profile,1);
      if(!op.absorb(searched.work,searched.cancelled)||!op.objective_trials(endpoints.actual_trials()))return false;
      if(outcome==rs_local_spr_outcome::unavailable)return false;
      if(searched.cancelled||kernel.cancellation.stop_requested())return fail(err,errc::resource_limit,0,"part search cancelled");
      report.search_censored|=!searched.completed;
      local::range members{};
      if(!append_members(s.carrier(),locus,pending_members,members,op)||!op.take()||!pending.push(members,err))return false;
      s.budgets.controller->note_copy(sizeof(members));++report.loci;
      rng=searched.next_rng_state;report.next_rng=rng;
      if(endpoints.count()){
        const auto selected_best=endpoints.best_index()!=none?endpoints.best_index():0;
        const auto* best=endpoints.at(selected_best,err);if(!best)return false;
        // A best endpoint enriches the grammar even when neutral or worse.
        // Strict search absorption is reported only against its own restart0.
        report.strict_grafts+=best->contextual_total<baseline.identity_total;
        auto& retained=saved[report.grafts];uint64_t paid{};bool cancelled{};
        const bool stored=retained.assign({best->words.data(),best->words.size()},{best->members.data(),best->members.size()},
          best->contextual_total,best->contextual_ua,op.remaining(),paid,cancelled,err);
        if(!op.absorb(paid,cancelled)||!stored)return false;
        local::values updated{*s.budgets.domain};buffer<uint64_t> ports{*s.budgets.scratch,true};
        bool outside{};local::endpoint_stage_metrics staged{};
        if(!stage(accumulated,locus,retained,updated,ports,outside,staged)||
           !input_changes(accumulated,ports,changed_input_ports,op))return false;
        if(!add(admitted_contexts,staged.new_contexts,err)||!add(retired_ports,staged.retired_ports,err)||
           !add(retired_contexts,staged.retired_contexts,err))return false;
        changed|=!changed_input_ports.empty()||outside||staged.new_contexts||staged.retired_ports||staged.retired_contexts;
        rs_local_domain_access::exchange_values(accumulated,updated);graft_cuts[report.grafts++]=locus;
      }
      return true;
    }();
    if(!locus_completed){
      while(pending.size()>prior_rows)pending.pop();while(pending_members.size()>prior_members)pending_members.pop();
      while(changed_input_ports.size()>prior_changes)changed_input_ports.pop();
      report.loci=prior_loci;report.strict_grafts=prior_strict;report.next_rng=rng=prior_rng;
      if(err.code==errc::resource_limit&&!kernel.cancellation.stop_requested()){
        report.search_censored=true;report.stop=rs_local_line_part_stop::search_censored;err={};break;}
      return false;
    }
    if(no_loci)break;
  }
  local::line_probe_metrics collective{};
  if(!probe(accumulated,winner,collective,2))return false;
  report.collective_prefixes=collective.prefixes;
  report.collective_unresolved=!collective.completed;
  report.collective=collective.completed?(collective.total<report.before_total?
    rs_local_line_probe_result::improved:rs_local_line_probe_result::uncensored_refutation):rs_local_line_probe_result::censored;
  if(collective.verified&&collective.total<report.after_total){report.after_total=collective.total;report.after_ua=collective.ua;}
  else winner.clear();
  // A collective censor keeps its own unresolved flag, even after every small
  // union completes. A clean collective refutation makes this confirmatory.
  if(!collective.completed||report.after_total==report.before_total){
    local::values identity{*s.budgets.domain};local::metrics projected{};
    // Derive every independent small union from the FINAL collective PLAN.
    // Its frozen-carrier identity fixes exterior topology with labels free;
    // inactive optional definitions may be absent from this small language.
    bool based=local::identity_from_carrier(accumulated,s.carrier(),identity,*s.budgets.scratch,
      op.remaining(),projected,err);
    if(!op.absorb(projected.work,projected.cancelled))return false;
    if(based)based=within_plan(accumulated,identity,op);
    if(!based){
      if(err.code!=errc::resource_limit||kernel.cancellation.stop_requested())return false;
      err={};report.stop=rs_local_line_part_stop::fallback_censored;
    }else for(uint64_t i=0;i<report.grafts;++i){
      local::values single{*s.budgets.domain};buffer<rs_conditional_chart_choice> single_word{*s.budgets.controller,true};
      local::line_probe_metrics measured{};++report.fallback_probes;
      buffer<uint64_t> ports{*s.budgets.scratch,true};bool outside{};local::endpoint_stage_metrics staged{};
      bool queried=stage(identity,graft_cuts[i],saved[i],single,ports,outside,staged)&&
        within_plan(accumulated,single,op)&&probe(single,single_word,measured);
      if(!queried){
        if(err.code!=errc::resource_limit||kernel.cancellation.stop_requested())return false;
        err={};report.stop=rs_local_line_part_stop::fallback_censored;break;
      }
      if(collective.completed&&measured.verified&&measured.total<collective.total)
        return fail(err,errc::invalid_graph,key,"single graft contradicts the completed collective optimum");
      report.fallback_completed+=measured.completed;
      if(measured.verified&&measured.total<report.after_total){
        buffer<rs_conditional_chart_choice> lifted{*s.budgets.controller,true};local::metrics rebound{};
        const bool selected=local::rebind_selected_word(single,none,{single_word.data(),single_word.size()},accumulated,
          lifted,*s.budgets.controller,*s.budgets.scratch,op.remaining(),rebound,err);
        if(!op.absorb(rebound.work,rebound.cancelled))return false;
        if(!selected){
          if(err.code!=errc::resource_limit||kernel.cancellation.stop_requested())return false;
          err={};report.stop=rs_local_line_part_stop::fallback_censored;break;
        }
        winner=static_cast<buffer<rs_conditional_chart_choice>&&>(lifted);
        report.after_total=measured.total;report.after_ua=measured.ua;
      }
      if(!measured.completed)report.stop=rs_local_line_part_stop::fallback_censored;
    }
  }
  // Admit all durable logical banks before exchanging the immutable language.
  auto& cursor=s.cursor.session;uint64_t count{},members{};
  if(!checked_add(cursor.used_loci.size(),pending.size(),count)||
     !checked_add(cursor.used_members.size(),pending_members.size(),members)||count>__SIZE_MAX__||members>__SIZE_MAX__)
    return fail(err,errc::overflow,key,"part used-locus history overflows");
  if(!op.take(2)||!cursor.used_loci.reserve(size_t(count),err)||!cursor.used_members.reserve(size_t(members),err))return false;
  rs_conditional_chart_builder language;
  if(changed){rs_conditional_chart_update_metrics compiled{};
    const bool ready=conditional::configuration_access::initialize_local(language,s.carrier(),accumulated,
      *s.budgets.domain,*s.budgets.scratch,op.remaining(),compiled,err,&s.language);
    if(!op.absorb(compiled.update.work,compiled.update.cancelled)||!ready)return false;
  }
  uint64_t after_retired_ports=s.progress.retired_ports,after_retired_contexts=s.progress.retired_contexts;
  if(!add(after_retired_ports,retired_ports,err)||!add(after_retired_contexts,retired_contexts,err))return false;
  uint64_t terminal{};
  if(!checked_add(pending_members.size(),pending.size(),terminal)||
     (changed&&!checked_add(terminal,2,terminal))||!op.take(terminal))return false;
  if(kernel.cancellation.stop_requested())return fail(err,errc::resource_limit,0,"part round cancelled before publication");
  const auto member_base=cursor.used_members.size();
  // All capacities and WORK are held. These stores cannot allocate or fail.
  for(const auto member:pending_members){(void)cursor.used_members.push(member,err);s.budgets.controller->note_copy(sizeof(member));}
  for(const auto range:pending){(void)cursor.used_loci.push({key,report.input_revision,member_base+range.first,range.count},err);
    s.budgets.controller->note_copy(sizeof(local::session_locus));}
  cursor.line_rng=rng;s.budgets.controller->note_copy(sizeof(uint64_t));
  if(changed){report.new_contexts=admitted_contexts;
    conditional::configuration_access::exchange(s.language,language);
    rs_local_domain_access::exchange_values(s.model,accumulated);report.result_revision=s.model.revision;
    s.progress.retired_ports=after_retired_ports;s.progress.retired_contexts=after_retired_contexts;
    s.budgets.controller->note_copy(2*sizeof(uint64_t));
    // The next owner transaction validates this already published closed
    // round. Synchronize logical revision and withdraw old numerical/tier
    // authority here, before selected-word adoption can copy the epoch.
    auto& progress=cursor.progress;progress.revision=s.model.revision;
    progress.completion=rs_local_session_completion::none;
    progress.grammar.lower_available=progress.grammar.upper_verified=
      progress.pool.lower_available=progress.pool.upper_verified=false;
    progress.identity_verified=progress.enriched=progress.repartition_complete=
      progress.placement_terminal=progress.pool_one_away_terminal=progress.parts_terminal=false;
    cursor.cycle_changed=true;
  }
  report.closed=true;
  if(report.after_total<report.before_total)report.stop=rs_local_line_part_stop::improved;
  else if(report.stop==rs_local_line_part_stop::none){
    if(!report.cash_verified||report.collective_unresolved)report.stop=rs_local_line_part_stop::collective_censored;
    else if(report.search_censored)report.stop=rs_local_line_part_stop::search_censored;
    else if(no_loci&&!report.loci)report.stop=rs_local_line_part_stop::no_loci;
    else if(!report.grafts)report.stop=rs_local_line_part_stop::draw_terminal;
    else if(report.fallback_completed==report.grafts)report.stop=rs_local_line_part_stop::neighborhood_terminal;
    else report.stop=rs_local_line_part_stop::fallback_censored;
  }
  return true;
}
}
