#include "rs_local_contributor_domain_internal.hpp"
#include "rs_local_experiment_internal.hpp"
#include "rs_local_contributor_search.hpp"
#include "rs_local_endpoint_context_internal.hpp"
#include "rs_local_spr_execution_internal.hpp"
#include "rs_local_contributor_ownership.hpp"
#include "rs_local_contributor_staging.hpp"
#include <ogi/utility.hpp>

namespace ogi_phylo {
namespace {
namespace local=rs_local_contributor_detail;
using control=rs_conditional_chart_detail::configuration_access;
bool add(uint64_t& total,uint64_t amount,error& err) noexcept {
  return checked_add(total,amount,total)||fail(err,errc::overflow,0,"local domain accounting overflows");
}
struct copy_observation {
  memory_budget* roles[8];uint64_t before[8]{};
  explicit copy_observation(rs_local_domain_budgets b) noexcept
    :roles{b.controller,b.domain,b.observations,b.context,b.local_owner,b.scratch,b.primary,b.alternate}{
    for(size_t i=0;i<8;++i)before[i]=roles[i]->tracked_copy_bytes();
  }
  bool finish(uint64_t& total,error& err) const noexcept {
    uint64_t copied{};
    for(size_t i=0;i<8;++i){const auto now=roles[i]->tracked_copy_bytes();
      if(now<before[i]||!add(copied,now-before[i],err))return err.code!=errc::none?false:
        fail(err,errc::overflow,i,"local domain provider copy observation wrapped");
    }
    return add(total,copied,err);
  }
};
template<class T> void exchange_buffer(buffer<T>& a,buffer<T>& b) noexcept {
  auto first=static_cast<buffer<T>&&>(a);a=static_cast<buffer<T>&&>(b);b=static_cast<buffer<T>&&>(first);
}
template<class T> void exchange_scalar(T& a,T& b) noexcept {T first=a;a=b;b=first;}
void clear_fold(rs_fold& value) noexcept {value.~rs_fold();::new(static_cast<void*>(&value)) rs_fold{};}
bool observe_current(const rs_fold& source,memory_budget& query,rs_context_limits limits,
    uint64_t& work,bool& cancelled,uint64_t& count,error& err) noexcept {
  const rs_fold* roots[]{&source};buffer<local::backing_record> owners{query,true};
  if(!rs_locus_trajectory_detail::access::observe_backings(roots,1,query,owners,limits,work,cancelled,err))return false;
  count=0;for(const auto& owner:owners)count+=uint64_t(owner.topology_bearing);return true;
}
bool locate_members(const rs_fold& source,const local::values& model,local::range members,uint64_t& found,
    rs_context_limits limits,uint64_t& count,bool& cancelled,error& err) noexcept {
  local::meter work{limits,count,cancelled,err};found=local::none;
  if(!local::valid_range(members,model.members.size()))return fail(err,errc::invalid_graph,0,"local domain member binding is invalid");
  for(uint64_t id=0;id<source.node_count();++id){
    if(!work.take())return false;
    const auto* node=source.node(id);if(node->clade.count!=members.count)continue;
    auto cursor=source.begin_clade(id);uint64_t rank{};bool same=true;
    for(uint64_t m=0;m<members.count;++m){if(!work.take())return false;
      if(!source.next_clade(cursor,rank)||rank!=model.members[size_t(members.first+m)]){same=false;break;}}
    if(same){if(found!=local::none)return fail(err,errc::invalid_graph,id,"local domain member binding is ambiguous");found=id;}
  }
  return work.take(0);
}
}

bool rs_local_domain_access::valid_budgets(rs_local_domain_budgets b,const load_options& output,error& err) noexcept {
  memory_budget* roles[]{b.controller,b.domain,b.observations,b.context,b.local_owner,b.scratch,b.primary,b.alternate};
  for(size_t i=0;i<8;++i){
    if(!roles[i]||!roles[i]->limit())return fail(err,errc::invalid_graph,i,"local domain needs explicit positive memory roles");
    for(size_t j=0;j<i;++j)if(roles[i]==roles[j])return fail(err,errc::invalid_graph,i,"local domain memory roles must be distinct");
  }
  if(output.memory!=b.primary||output.root_boundary.storage||output.root_boundary.genome.id||output.root_boundary.genome.count)
    return fail(err,errc::invalid_graph,0,"local domain output must use PRIMARY and ordinary reference UA");
  return true;
}
void rs_local_domain_access::destroy(rs_local_domain::state*& value,memory_budget& memory) noexcept {
  if(value){auto* old=value;value=nullptr;old->~state();memory.deallocate(old);}
}
bool rs_local_domain_access::generation_available(const rs_local_domain& owner,error& err) noexcept {
  return (owner.generation_&&owner.generation_!=__UINT64_MAX__)||
    fail(err,errc::resource_limit,0,"local owner generation is exhausted");
}
void rs_local_domain_access::installed(rs_local_domain& owner) noexcept {++owner.generation_;}
bool rs_local_domain_access::charge_persistence(rs_local_domain& owner,uint64_t amount,error& err) noexcept {
  if(!owner.data_)return fail(err,errc::invalid_graph,0,"local persistence diagnostic owner is unavailable");
  return owner.data_->cursor.absorb(local::work_role::persistence,amount,err);
}
void rs_local_domain_access::exchange_values(local::values& a,local::values& b) noexcept {
  exchange_scalar(a.band,b.band);exchange_scalar(a.limits,b.limits);exchange_scalar(a.revision,b.revision);
  exchange_scalar(a.leaves,b.leaves);exchange_scalar(a.sites,b.sites);exchange_scalar(a.classes,b.classes);
  exchange_scalar(a.legacy_origins,b.legacy_origins);exchange_scalar(a.primary,b.primary);
  exchange_buffer(a.protected_members,b.protected_members);exchange_buffer(a.ports,b.ports);
  exchange_buffer(a.partitions,b.partitions);exchange_buffer(a.contexts,b.contexts);
  exchange_buffer(a.nodes,b.nodes);exchange_buffer(a.outside,b.outside);exchange_buffer(a.members,b.members);
}
void rs_local_domain_access::exchange_epoch(local::epoch& a,local::epoch& b) noexcept {
  exchange_scalar(a.policy,b.policy);exchange_scalar(a.acquisition,b.acquisition);exchange_scalar(a.persistence,b.persistence);
  exchange_scalar(a.original_leaves,b.original_leaves);exchange_scalar(a.initial_rng,b.initial_rng);exchange_scalar(a.next_rng,b.next_rng);
  exchange_scalar(a.moves,b.moves);exchange_scalar(a.starts,b.starts);exchange_scalar(a.adoptions,b.adoptions);
  exchange_buffer(a.rows,b.rows);exchange_buffer(a.history_members,b.history_members);exchange_buffer(a.part_members,b.part_members);
  exchange_buffer(a.changed_parts,b.changed_parts);exchange_buffer(a.part_keys,b.part_keys);
  exchange_buffer(a.part_roles,b.part_roles);
}
void rs_local_domain_access::refresh(rs_local_domain::state& s) noexcept {
  auto& p=s.progress;const auto& model=s.model;const auto& epoch=s.cursor;
  p.allowances={epoch.acquisition.limit,epoch.acquisition.spent,epoch.persistence.limit,epoch.persistence.spent};
  p.revision=model.revision;p.leaves=model.leaves;p.sites=model.sites;p.classes=model.classes;
  p.ports=model.ports.size();p.partitions=model.partitions.size();p.contexts=model.contexts.size();
  p.logical_local_entries=model.contexts.size();p.legacy_donors=0;p.carrier_handles=1;
  // whole_backings is refreshed by the confined actual backing walk, not
  // inferred from a facade/roster count. External paused roots are separate.
  p.loci=epoch.rows.size();p.moves=epoch.moves;p.starts=epoch.starts;p.adoptions=epoch.adoptions;p.next_rng=epoch.next_rng;
  p.score=s.verification.score;p.ua=s.verification.ua_score;p.changed_parts=epoch.changed_parts.size();
  p.new_contexts=p.no_change=p.outside_projections=0;
  for(const auto& row:epoch.rows){p.new_contexts+=row.new_contexts;p.no_change+=uint64_t(!row.new_contexts&&!row.adopted);p.outside_projections+=uint64_t(row.outside_changed);}
  p.work=epoch.acquisition.spent;p.domain_current_bytes=s.budgets.domain->current();p.domain_peak_bytes=s.budgets.domain->peak();
  p.controller_current_bytes=s.budgets.controller->current();p.ready=p.retained=s.verification.completed;
}
rs_local_domain::~rs_local_domain(){reset();}
void rs_local_domain::reset() noexcept {
  if(data_)rs_local_domain_access::destroy(data_,*memory_);
  memory_=nullptr;
  generation_=generation_&&generation_!=__UINT64_MAX__?generation_+1:0;
}

bool rs_local_domain::initialize(const rs_conditional_chart_builder& legacy,const rs_fold& carrier,
    uint64_t primary_cut,const uint64_t* protected_cuts,size_t protected_count,uint64_t seed,
    rs_locus_trajectory_limits policy,rs_local_domain_allowances allowances,rs_local_domain_budgets budgets,
    const load_options& output,rs_local_domain_metrics& report,error& err) noexcept {
  return initialize_selected(false,legacy,carrier,primary_cut,protected_cuts,protected_count,seed,
    policy,allowances,budgets,output,report,err);
}
bool rs_local_domain::initialize_selected(bool experiment,const rs_conditional_chart_builder& legacy,const rs_fold& carrier,
    uint64_t primary_cut,const uint64_t* protected_cuts,size_t protected_count,uint64_t seed,
    rs_locus_trajectory_limits policy,rs_local_domain_allowances allowances,rs_local_domain_budgets budgets,
    const load_options& output,rs_local_domain_metrics& report,error& err) noexcept {
  report={};
  if(policy.experiment!=(experiment?rs_locus_experiment_kind::moderate:rs_locus_experiment_kind::legacy))
    return fail(err,errc::unsupported,0,"local experiment policy requires its named initializer");
  if(!rs_local_domain_access::generation_available(*this,err))return false;
  if(data_||(!protected_cuts&&protected_count)||!rs_local_domain_access::valid_budgets(budgets,output,err))
    return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"local domain destination or protection span is invalid");
  if(control::local_mode(legacy))return fail(err,errc::unsupported,0,"local domain conversion needs a legacy whole-source language");
  const memory_budget* source_roles[]{budgets.controller,budgets.domain,budgets.context,budgets.local_owner,
    budgets.scratch,budgets.primary,budgets.alternate};
  if(!rs_conditional_chart_detail::io_sources(carrier,nullptr,0,source_roles,7,err))return false;
  if(!allowances.work_limit||allowances.work_limit>600000000000ULL||allowances.work_spent>allowances.work_limit||
     !allowances.persistence_limit||allowances.persistence_limit>600000000000ULL||allowances.persistence_spent>allowances.persistence_limit)
    return fail(err,errc::invalid_graph,0,"local domain requires cumulative W/P allowances");
  if(!local::valid_epoch_policy(policy,err))return false;
  copy_observation copies{budgets};
  memory_=budgets.controller;void* raw=memory_->allocate(sizeof(state),err);if(!raw){memory_=nullptr;return false;}
  auto* staged=::new(raw) state{budgets,output};
  uint64_t spent=allowances.work_spent;bool cancelled{};
  const auto remaining=[&]() noexcept {
    auto limits=policy.search.local.kernel;
    const auto available=allowances.work_limit-spent;if(limits.work.max_work>available)limits.work.max_work=available;
    return limits;
  };
  const auto consume=[&](uint64_t amount) noexcept {
    return (amount<=allowances.work_limit-spent&&add(spent,amount,err))||
      fail(err,errc::overflow,spent,"local domain conversion exceeded cumulative W");
  };
  const bool done=[&]() noexcept {
    rs_conditional_chart_detail::builder_view source{};if(!control::view(legacy,source,err))return false;
    local::metrics captured{};
    const bool imported=local::capture(source,carrier,primary_cut,{protected_cuts,protected_count},staged->model,
      *budgets.scratch,remaining(),captured,err);
    cancelled|=captured.cancelled;
    if(!consume(captured.work)||!imported)return false;
    if(!staged->carriers[0].share_from(carrier,err))return false;
    rs_conditional_chart_update_metrics compiled{};
    const bool installed=control::initialize_local(staged->language,carrier,staged->model,*budgets.domain,
      *budgets.scratch,remaining(),compiled,err,nullptr);
    cancelled|=compiled.update.cancelled;
    if(!consume(compiled.update.work)||!installed)return false;
    // Compare the complete freshly installed value language before the old
    // producer is eligible for retirement. Counts/scores alone do not qualify.
    local::values checked{*budgets.domain};rs_conditional_chart_detail::builder_view installed_view{};
    if(!control::view(staged->language,installed_view,err))return false;
    local::metrics copied{};
    const bool recaptured=local::capture(installed_view,carrier,primary_cut,{protected_cuts,protected_count},checked,
      *budgets.scratch,remaining(),copied,err);
    cancelled|=copied.cancelled;
    if(!consume(copied.work)||!recaptured)return false;
    local::metrics compared{};bool same{};
    const bool equal=local::equal(staged->model,checked,remaining(),compared,same,err);
    cancelled|=compared.cancelled;
    if(!consume(compared.work)||!equal)return false;
    if(!same)return fail(err,errc::invalid_graph,0,"local domain conversion changed the complete represented language");
    rs_local_domain_access::exchange_values(staged->model,checked);
    const bool scored=carrier.score({remaining().work.max_work},staged->verification,err,budgets.scratch);
    if(!consume(staged->verification.work)||!scored)return false;
    local::metrics begun{};
    const bool initialized=staged->cursor.begin(staged->model,seed,policy,
      {allowances.work_limit,spent},{allowances.persistence_limit,allowances.persistence_spent},remaining(),begun,err);
    cancelled|=begun.cancelled;
    if(!consume(begun.work)||!initialized)return false;
    staged->cursor.acquisition.spent=spent;
    uint64_t observed_work{},backings{};
    const bool observed=observe_current(staged->carrier(),*budgets.scratch,remaining(),observed_work,cancelled,backings,err);
    if(!consume(observed_work)||!observed)return false;
    staged->cursor.acquisition.spent=spent;staged->progress.whole_backings=backings;
    if(!staged->verification.completed||cancelled)return false;
    return true;
  }();
  if(!done){report.work=spent-allowances.work_spent;report.cancelled=cancelled;
    report.allowances={allowances.work_limit,spent,allowances.persistence_limit,allowances.persistence_spent};
    rs_local_domain_access::destroy(staged,*memory_);memory_=nullptr;
    (void)copies.finish(report.copy_bytes,err);return false;}
  if(!copies.finish(staged->progress.copy_bytes,err)){
    report.allowances={allowances.work_limit,spent,allowances.persistence_limit,allowances.persistence_spent};
    rs_local_domain_access::destroy(staged,*memory_);memory_=nullptr;return false;
  }
  rs_local_domain_access::installed(*this);
  data_=staged;data_->progress.outcome=rs_local_spr_outcome::retained_incomplete;
  data_->progress.stop=rs_locus_trajectory_stop::locus_limit;data_->progress.published=true;
  rs_local_domain_access::refresh(*data_);report=data_->progress;return true;
}

bool rs_local_domain::inspect(rs_local_domain_metrics& report,error& err) const noexcept {
  if(!data_)return fail(err,errc::invalid_graph,0,"local domain is unavailable");
  rs_local_domain_access::refresh(*data_);report=data_->progress;return true;
}
rs_local_spr_outcome rs_local_domain::advance(uint64_t maximum,rs_local_domain_metrics& report,error& err,
    ogi::stop_token cancellation) noexcept {
  report={};err={};
  if(!data_||!maximum||maximum>16){fail(err,errc::invalid_graph,maximum,"local domain advance needs a live owner and bounded positive prefix");return report.outcome;}
  auto& s=*data_;const auto entry=s.cursor.rows.size();const auto work_before=s.cursor.acquisition.spent;
  using phase=rs_local_attempt_phase;
  auto& attempt=s.progress.attempt;
  const auto begin_attempt=[&]() noexcept {
    attempt={};attempt.present=true;attempt.locus_ordinal=s.cursor.rows.size();attempt.input_revision=s.model.revision;
    attempt.work_before_spent=attempt.work_after_spent=s.cursor.acquisition.spent;
  };
  const auto at=[&](phase current) noexcept {attempt.phase=current;attempt.phase_completed=false;};
  const auto completed=[&]() noexcept {attempt.phase_completed=true;};
  begin_attempt();at(phase::source_verification);
  copy_observation copies{s.budgets};
  s.progress.published=s.progress.completed=s.progress.cancelled=false;
  s.progress.stop=rs_locus_trajectory_stop::none;s.progress.stop_error={};
  const auto limits_for=[&](uint64_t reserve=0) noexcept {
    auto limits=s.cursor.policy.search.local.kernel;limits.cancellation=cancellation;
    if(limits.work.max_work>s.model.limits.kernel.work.max_work)limits.work=s.model.limits.kernel.work;
    if(limits.max_classes>s.model.limits.kernel.max_classes)limits.max_classes=s.model.limits.kernel.max_classes;
    if(limits.tile_classes>s.model.limits.kernel.tile_classes)limits.tile_classes=s.model.limits.kernel.tile_classes;
    limits.work.max_work=s.cursor.remaining(local::work_role::acquisition,limits.work.max_work);
    limits.work.max_work=reserve<=limits.work.max_work?limits.work.max_work-reserve:0;return limits;
  };
  const auto absorb=[&](uint64_t amount) noexcept {return s.cursor.absorb(local::work_role::acquisition,amount,err);};
  const auto take=[&](uint64_t amount=1,uint64_t reserve=0) noexcept {
    uint64_t charged{};bool stopped{};local::meter work{limits_for(reserve),charged,stopped,err};
    const bool ok=work.take(amount);s.progress.cancelled|=stopped;return absorb(charged)&&ok;
  };
  const auto absorb_values=[&](const local::metrics& cost) noexcept {
    s.progress.cancelled|=cost.cancelled;
    return absorb(cost.work);
  };
  const auto score=[&](const rs_fold& source,rs_score_metrics& result,uint64_t reserve=0) noexcept {
    const bool done=source.score({limits_for(reserve).work.max_work},result,err,s.budgets.scratch);
    return absorb(result.work)&&done;
  };
  bool failed{};uint64_t final_reserve{};
  rs_score_metrics seed{};
  const bool seeded=take(0)&&score(s.carrier(),seed);
  attempt.source_work=seed.work;attempt.source_error=err.code;
  if(!seeded)failed=true;
  else{
    completed();
    s.verification=seed;final_reserve=seed.work;
    at(phase::round_admission);
    if(final_reserve>s.cursor.remaining(local::work_role::acquisition,s.cursor.acquisition.limit)){
      fail(err,errc::resource_limit,s.cursor.acquisition.spent,"local domain cannot reserve fresh final whole verification");failed=true;
    }else completed();
  }
  for(uint64_t attempted=0;!failed&&attempted<maximum&&s.cursor.rows.size()<s.cursor.policy.max_loci;++attempted){
    if(s.cursor.moves>=s.cursor.policy.search.local.max_trials){s.progress.stop=rs_locus_trajectory_stop::trial_limit;break;}
    if(attempted)begin_attempt();
    const auto row_index=s.cursor.rows.size();rs_local_locus_metrics detail{};uint64_t round_reserve{};
    at(phase::round_admission);
    if(!checked_mul(final_reserve,3,round_reserve)||!limits_for(round_reserve).work.max_work){
      fail(err,errc::resource_limit,s.cursor.acquisition.spent,"local domain cannot reserve round and final whole gates");failed=true;break;}
    completed();
    const bool committed=[&]() noexcept {
      rs_locus_selection_index index{*s.budgets.scratch};rs_locus_selection_index_metrics indexed{};
      const auto& policy=s.cursor.policy;
      at(phase::selection_index);
      const bool prepared=index.initialize_whole(s.carrier(),policy.whole.min_leaves,policy.whole.max_leaves,
        policy.whole.max_leaves,policy.search.local.max_nodes,limits_for(round_reserve),indexed,err);
      if(!absorb(indexed.work)||!prepared)return false;
      completed();
      at(phase::selection);
      rs_locus_member_view excluded[16]{};size_t excluded_count{};
      if(!s.cursor.history(excluded,excluded_count,err))return false;
      auto rng=s.cursor.next_rng;detail.initial_rng=rng;
      const bool selected=index.select_unseen(rng,excluded,excluded_count,limits_for(round_reserve),detail.selection,err);
      attempt.selected=selected&&detail.selection.selected;
      attempt.member_count=attempt.selected?detail.selection.part_leaves:0;
      if(!absorb(detail.selection.work)||!selected)return false;
      completed();
      if(detail.selection.no_eligible){s.progress.stop=rs_locus_trajectory_stop::no_eligible;return true;}
      const auto cut=detail.selection.selected_cut;
      at(phase::member_binding);
      buffer<uint64_t> selection{*s.budgets.scratch,true};
      const auto* part=s.carrier().node(cut);
      if(!part)return fail(err,errc::invalid_graph,cut,"local domain selected clade disappeared");
      auto cursor=s.carrier().begin_clade(cut);uint64_t member{};
      for(uint64_t i=0;i<part->clade.count;++i){
        if(!take(1,round_reserve)||!s.carrier().next_clade(cursor,member)||!selection.push(member,err))
          return err.code!=errc::none?false:fail(err,errc::invalid_graph,cut,"local domain selected members ended early");
        s.budgets.scratch->note_copy(sizeof(uint64_t));
      }
      completed();at(phase::protection);
      buffer<uint64_t> protected_cuts{*s.budgets.scratch,true};
      const auto protect=[&](local::range members) noexcept {
        uint64_t bound{},count{};bool stopped{};
        const bool found=locate_members(s.carrier(),s.model,members,bound,limits_for(round_reserve),count,stopped,err);
        s.progress.cancelled|=stopped;if(!absorb(count)||!found)return false;
        if(bound==local::none)return fail(err,errc::unsupported,0,"local domain required complete protection is absent");
        for(const auto existing:protected_cuts){if(!take(1,round_reserve))return false;if(existing==bound)return true;}
        if(!take(1,round_reserve)||!protected_cuts.push(bound,err))return false;
        s.budgets.scratch->note_copy(sizeof(uint64_t));return true;
      };
      if(!protect(s.model.primary))return false;
      for(const auto members:s.model.protected_members)if(!protect(members))return false;
      for(const auto& port:s.model.ports)if(port.role==rs_conditional_port_role::mandatory&&!protect(port.members))return false;
      completed();at(phase::context);attempt.context_entered=true;
      rs_context context;rs_local_endpoint_detail::context_profile profile{*s.budgets.context};rs_context_metrics contextual{};
      const bool bounded=profile.initialize(context,s.carrier(),cut,*s.budgets.context,*s.budgets.scratch,
        limits_for(round_reserve),contextual,err);
      attempt.context_work=contextual.work;attempt.context_complete=bounded&&contextual.prepared;
      attempt.cancelled|=contextual.cancelled;
      if(!absorb(contextual.work)||!bounded)return false;
      completed();at(phase::preparation);
      rs_local_spr problem;rs_local_spr_preparation_metrics preparation{};auto search=policy.search;
      search.local.kernel=limits_for(round_reserve);
      search.local.max_trials-=s.cursor.moves;
      if(policy.experiment==rs_locus_experiment_kind::moderate){uint64_t bounded_trials{};
        if(!take(1,round_reserve)||!local::trial_bound(policy,selection.size(),bounded_trials,err))return false;
        if(search.local.max_trials>bounded_trials)search.local.max_trials=bounded_trials;
      }
      attempt.preparation_entered=true;
      const bool ready=problem.initialize_protected(context,protected_cuts.data(),protected_cuts.size(),
        *s.budgets.local_owner,*s.budgets.scratch,search.local,preparation,err);
      attempt.preparation_work=preparation.work;attempt.preparation_complete=ready&&preparation.prepared;
      attempt.cancelled|=preparation.cancelled;
      attempt.local_nodes=preparation.nodes;attempt.classes=preparation.classes;
      attempt.active_classes=preparation.patterns.active_classes;attempt.invariant_classes=preparation.patterns.invariant_classes;
      attempt.profile_complete=preparation.patterns.prepared;
      if(!absorb(preparation.work)||!ready)return false;
      completed();at(phase::seed_binding);
      rs_locus_trajectory_detail::seed_witness witness{};bool reused{};
      if(!take(1,round_reserve)||!witness.source.share_from(s.carrier(),err))return false;
      witness.verification=s.verification;s.budgets.controller->note_copy(sizeof(rs_score_metrics)+sizeof(rs_fold*));
      uint64_t search_reserve=round_reserve;
      if(policy.experiment==rs_locus_experiment_kind::moderate){
        uint64_t staging{};local::metrics planned{};
        const bool bounded=local::staging_headroom(s.carrier(),s.model,s.cursor,selection.size(),protected_cuts.size(),
          *s.budgets.scratch,limits_for(round_reserve),staging,planned,err);
        if(!absorb_values(planned)||!bounded)return false;
        if(!checked_add(round_reserve,staging,search_reserve))
          return fail(err,errc::overflow,0,"local domain search and staging reservation overflows");
        if(!limits_for(search_reserve).work.max_work)
          return fail(err,errc::resource_limit,s.cursor.acquisition.spent,"local domain cannot reserve finite postsearch staging");
      }
      local::collection endpoints{*s.budgets.controller};rs_local_spr_execution_detail::pool execution{*s.budgets.controller};
      search.local.kernel=limits_for(search_reserve);
      completed();at(phase::search);attempt.search_entered=true;
      const auto searched=rs_locus_trajectory_detail::access::multistart_structural(problem,rng,*s.budgets.controller,
        search,endpoints,detail.search,err,&witness,reused,profile,policy.whole.retain_per_locus,&execution);
      attempt.search_returned=true;attempt.search_outcome=searched;attempt.search_stop=detail.search.stop;
      attempt.search_error=detail.search.stop_error.code!=errc::none?detail.search.stop_error.code:err.code;
      attempt.search_work=detail.search.work;attempt.search_retained=detail.search.retained;
      attempt.starts_attempted=detail.search.starts_attempted;attempt.starts_finished=detail.search.starts_finished;
      attempt.start_duplicates=detail.search.start_duplicates;attempt.sweeps_attempted=detail.search.sweeps_attempted;
      attempt.sweeps_completed=detail.search.sweeps_completed;attempt.moves_scored=detail.search.moves_scored;
      attempt.local_endpoints=detail.search.local_endpoints;attempt.selected_endpoints=detail.search.selected_endpoints;
      attempt.cancelled|=detail.search.cancelled;
      if(!absorb(detail.search.work)||searched==rs_local_spr_outcome::unavailable)return false;
      if(detail.search.cancelled||cancellation.stop_requested())return fail(err,errc::resource_limit,0,"local domain acquisition cancelled");
      completed();at(phase::model_copy);
      local::values staged_model{*s.budgets.domain};local::metrics copied{};
      const bool cloned=local::copy(staged_model,s.model,limits_for(round_reserve),copied,err);
      if(!absorb_values(copied)||!cloned)return false;
      completed();
      buffer<uint64_t> changed_keys{*s.budgets.scratch,true};
      uint64_t admitted_contexts{};bool any_change{},outside_changed{};
      for(uint64_t n=0;n<endpoints.count();++n){
        at(phase::endpoint_binding);
        const auto* endpoint=endpoints.at(n,err);if(!endpoint)return false;
        local::splice replacement{*s.budgets.scratch};uint64_t setup{};bool stopped{};
        const bool spliced=replacement.initialize(s.carrier(),cut,*endpoint,limits_for(round_reserve),setup,stopped,err);
        s.progress.cancelled|=stopped;if(!absorb(setup)||!spliced)return false;
        completed();at(phase::projection);
        local::values proposal{*s.budgets.domain};local::metrics projected{};
        const bool normalized=local::project(staged_model,replacement,proposal,*s.budgets.scratch,
          limits_for(round_reserve),projected,err);
        if(!absorb_values(projected)||!normalized)return false;
        completed();at(phase::merge);
        local::values updated{*s.budgets.domain};local::metrics merged{};buffer<uint64_t> changed{*s.budgets.scratch,true};bool outside{};
        const bool added=local::merge(staged_model,proposal,updated,*s.budgets.scratch,limits_for(round_reserve),merged,changed,outside,err);
        if(!absorb_values(merged)||!added)return false;
        outside_changed|=outside;
        if(!changed.empty()){
          if(updated.contexts.size()<staged_model.contexts.size())return fail(err,errc::invalid_graph,0,"local merge unexpectedly removed contexts");
          if(!add(admitted_contexts,updated.contexts.size()-staged_model.contexts.size(),err))return false;
          for(const auto p:changed){
            // Existing PLAN membership/order is stable during nonadopting
            // merges. Keep one coverage coordinate per genuinely changed part.
            bool seen{};for(const auto old:changed_keys){if(!take(1,round_reserve))return false;if(old==p){seen=true;break;}}
            if(!seen){if(!take(1,round_reserve)||!changed_keys.push(p,err))return false;s.budgets.scratch->note_copy(sizeof(uint64_t));}
          }
          rs_local_domain_access::exchange_values(staged_model,updated);any_change=true;
        }
        completed();
      }
      bool adopted=endpoints.best_index()!=local::none;
      uint64_t retired_ports{},retired_contexts{},after_retired_ports=s.progress.retired_ports,
        after_retired_contexts=s.progress.retired_contexts;
      const auto target=1-s.active;rs_score_metrics round_verified{};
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
        completed();at(phase::endpoint_binding);
        local::splice replacement{*s.budgets.scratch};uint64_t setup{};
        const bool spliced=replacement.initialize(s.carrier(),cut,*best,limits_for(2*final_reserve),setup,stopped,err);
        s.progress.cancelled|=stopped;if(!absorb(setup)||!spliced)return false;
        completed();at(phase::projection);
        local::values identity{*s.budgets.domain},rebased{*s.budgets.domain};local::metrics projected{},rebuilt{};
        const bool normalized=local::project(staged_model,replacement,identity,*s.budgets.scratch,limits_for(2*final_reserve),projected,err);
        if(!absorb_values(projected)||!normalized)return false;
        completed();at(phase::rebase);
        const bool refreshed=local::rebase(staged_model,identity,rebased,*s.budgets.scratch,limits_for(2*final_reserve),rebuilt,
          retired_ports,retired_contexts,err);
        if(!absorb_values(rebuilt)||!refreshed)return false;
        rs_local_domain_access::exchange_values(staged_model,rebased);any_change=true;
        detail.adopted=true;
        if(!add(after_retired_ports,retired_ports,err)||!add(after_retired_contexts,retired_contexts,err))return false;
        completed();
      }
      rs_conditional_chart_builder candidate;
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
      completed();at(phase::epoch_copy);
      local::epoch staged_epoch{*s.budgets.controller};local::metrics epoch_copied{};
      const bool cloned_epoch=local::copy_epoch(staged_epoch,s.cursor,limits_for(final_reserve),epoch_copied,err);
      if(!absorb_values(epoch_copied)||!cloned_epoch)return false;
      completed();at(phase::epoch_append);
      buffer<rs_locus_member_view> coverage{*s.budgets.scratch,true};
      for(const auto p:changed_keys){
        if(p>=s.model.ports.size())return fail(err,errc::invalid_graph,p,"local coverage port is unavailable");
        const auto members=s.model.ports[size_t(p)].members;
        if(!take(1,final_reserve)||!coverage.push({s.model.members.data()+size_t(members.first),size_t(members.count)},err))return false;
        s.budgets.scratch->note_copy(sizeof(rs_locus_member_view));
      }
      local::metrics appended{};
      if(detail.search.start_duplicates>detail.search.starts_finished)return fail(err,errc::invalid_graph,0,"local search duplicate starts exceed completed starts");
      const auto genuine=detail.search.starts_finished-detail.search.start_duplicates;
      const bool recorded=staged_epoch.append({selection.data(),selection.size()},{coverage.data(),coverage.size()},
        detail.search.next_rng_state,detail.search.moves_scored,genuine,admitted_contexts,
        adopted,outside_changed,limits_for(final_reserve),appended,err);
      if(!absorb_values(appended)||!recorded||!take(0,final_reserve))return false;
      staged_epoch.acquisition=s.cursor.acquisition;staged_epoch.persistence=s.cursor.persistence;
      detail.next_rng=detail.search.next_rng_state;detail.moves=detail.search.moves_scored;detail.starts=genuine;
      detail.new_contexts=admitted_contexts;detail.changed_parts=coverage.size();detail.outside_changed=outside_changed;
      detail.no_change=!admitted_contexts&&!adopted;detail.score=round_verified.score;detail.ua=round_verified.ua_score;
      detail.committed=detail.detail_available=true;
      completed();at(phase::inventory);
      uint64_t ownership_work{},backings{};bool ownership_cancelled{};
      const bool observed=observe_current(adopted?s.carriers[target]:s.carrier(),*s.budgets.scratch,limits_for(final_reserve),
        ownership_work,ownership_cancelled,backings,err);
      s.progress.cancelled|=ownership_cancelled;if(!absorb(ownership_work)||!observed)return false;
      completed();at(phase::final_verification);
      rs_score_metrics final{};
      if(!score(adopted?s.carriers[target]:s.carrier(),final)||final.score!=round_verified.score||final.ua_score!=round_verified.ua_score)
        return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"local completed-boundary final whole check differs");
      if(!take(0))return false;
      staged_epoch.acquisition=s.cursor.acquisition;staged_epoch.persistence=s.cursor.persistence;
      // All fallible operations have completed. Exchange only private owned
      // pairs/cursors; destruction after this boundary retires the old version.
      if(any_change){control::exchange(s.language,candidate);rs_local_domain_access::exchange_values(s.model,staged_model);}
      rs_local_domain_access::exchange_epoch(s.cursor,staged_epoch);
      if(adopted)s.active=target;
      s.verification=final;s.details[row_index]=detail;s.progress.retired_ports=after_retired_ports;
      s.progress.retired_contexts=after_retired_contexts;s.progress.whole_backings=backings;s.progress.published=true;
      at(phase::committed);attempt.committed=true;completed();return true;
    }();
    // Context/problem/private versions are retired before clearing the no-
    // longer-current slot; old external paused owners retain their own pins.
    clear_fold(s.carriers[1-s.active]);
    if(!committed){failed=true;break;}
    if(detail.selection.no_eligible)break;
    if(detail.search.outcome==rs_local_spr_outcome::retained_incomplete){s.progress.stop=rs_locus_trajectory_stop::local_limit;break;}
  }
  if(!failed&&s.cursor.rows.size()==entry){rs_score_metrics final{};
    at(phase::final_verification);
    if(!score(s.carrier(),final)||final.score!=s.verification.score||final.ua_score!=s.verification.ua_score){
      if(err.code==errc::none)fail(err,errc::invalid_graph,0,"local domain final fresh whole check differs");
      failed=true;
    }else{s.verification=final;completed();}
  }
  if(failed){attempt.failure_code=err.code;s.progress.stop_error=err;s.progress.cancelled|=cancellation.stop_requested();
    s.progress.stop=s.progress.cancelled?rs_locus_trajectory_stop::cancelled:
      err.code==errc::resource_limit?rs_locus_trajectory_stop::work_limit:rs_locus_trajectory_stop::invalid;
    s.progress.outcome=err.code==errc::resource_limit?rs_local_spr_outcome::retained_incomplete:rs_local_spr_outcome::unavailable;
  }else{
    s.progress.completed=s.cursor.rows.size()==s.cursor.policy.max_loci;
    s.progress.outcome=s.progress.completed||s.progress.stop==rs_locus_trajectory_stop::no_eligible?
      rs_local_spr_outcome::complete:rs_local_spr_outcome::retained_incomplete;
    if(s.progress.stop==rs_locus_trajectory_stop::none)s.progress.stop=rs_locus_trajectory_stop::locus_limit;
  }
  if(!copies.finish(s.progress.copy_bytes,err)){
    if(!failed){at(phase::reporting);attempt.failure_code=err.code;}
    s.progress.stop=rs_locus_trajectory_stop::invalid;s.progress.stop_error=err;
    s.progress.outcome=rs_local_spr_outcome::unavailable;
  }
  attempt.work_after_spent=s.cursor.acquisition.spent;
  attempt.cancelled|=s.progress.cancelled||cancellation.stop_requested();
  rs_local_domain_access::refresh(s);report=s.progress;
  report.work=s.cursor.acquisition.spent-work_before;report.published=s.cursor.rows.size()>entry;
  return report.outcome;
}
const rs_fold* rs_local_domain::carrier_view(error& err) const noexcept {
  if(!data_||!data_->verification.completed){fail(err,errc::invalid_graph,0,"local domain has no verified current carrier");return nullptr;}
  return &data_->carrier();
}
const rs_conditional_chart_builder* rs_local_domain::language_view(error& err) const noexcept {
  if(!data_){fail(err,errc::invalid_graph,0,"local domain language is unavailable");return nullptr;}
  return &data_->language;
}
bool rs_local_domain::finish(rs_fold& output,rs_local_domain_metrics& report,error& err) const noexcept {
  const auto* source=carrier_view(err);return source&&output.share_from(*source,err)&&inspect(report,err);
}
bool rs_local_domain::inspect_locus(uint64_t index,rs_local_locus_metrics& out,error& err) const noexcept {
  if(!data_||index>=data_->cursor.rows.size())return fail(err,errc::invalid_graph,index,"local domain locus is unavailable");
  const auto& row=data_->cursor.rows[size_t(index)];out=data_->details[size_t(index)];
  out.initial_rng=row.initial_rng;out.next_rng=row.next_rng;out.moves=row.moves;out.starts=row.starts;
  out.member_count=row.members.count;
  out.selection.part_leaves=row.members.count;
  out.new_contexts=row.new_contexts;out.changed_parts=row.changed_parts.count;out.adopted=row.adopted;
  out.outside_changed=row.outside_changed;out.no_change=!row.new_contexts&&!row.adopted;out.committed=true;return true;
}
bool rs_local_domain::inspect_locus_member(uint64_t locus,uint64_t ordinal,uint64_t& out,error& err) const noexcept {
  if(!data_||locus>=data_->cursor.rows.size())return fail(err,errc::invalid_graph,locus,"local domain locus is unavailable");
  const auto members=data_->cursor.rows[size_t(locus)].members;
  if(!local::valid_range(members,data_->cursor.history_members.size())||ordinal>=members.count)
    return fail(err,errc::invalid_graph,ordinal,"local domain locus member is unavailable");
  out=data_->cursor.history_members[size_t(members.first+ordinal)];return true;
}
bool rs_local_domain::changed_member_count(uint64_t locus,uint64_t part,uint64_t& out,error& err) const noexcept {
  if(!data_||locus>=data_->cursor.rows.size())return fail(err,errc::invalid_graph,locus,"local domain locus is unavailable");
  const auto changes=data_->cursor.rows[size_t(locus)].changed_parts;
  if(!local::valid_range(changes,data_->cursor.changed_parts.size())||part>=changes.count)
    return fail(err,errc::invalid_graph,part,"local domain changed part is unavailable");
  const auto key=data_->cursor.changed_parts[size_t(changes.first+part)];
  if(key>=data_->cursor.part_keys.size())return fail(err,errc::invalid_graph,key,"local domain changed key is invalid");
  out=data_->cursor.part_keys[size_t(key)].count;return true;
}
bool rs_local_domain::inspect_changed_member(uint64_t locus,uint64_t part,uint64_t ordinal,uint64_t& out,error& err) const noexcept {
  uint64_t count{};if(!changed_member_count(locus,part,count,err))return false;
  if(ordinal>=count)return fail(err,errc::invalid_graph,ordinal,"local domain changed member is unavailable");
  const auto changes=data_->cursor.rows[size_t(locus)].changed_parts;
  const auto key=data_->cursor.changed_parts[size_t(changes.first+part)];const auto members=data_->cursor.part_keys[size_t(key)];
  if(!local::valid_range(members,data_->cursor.part_members.size()))return fail(err,errc::invalid_graph,key,"local domain changed member range is invalid");
  out=data_->cursor.part_members[size_t(members.first+ordinal)];return true;
}
} // namespace ogi_phylo
