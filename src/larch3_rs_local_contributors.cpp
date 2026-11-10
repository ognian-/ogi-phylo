#include <ogi_phylo/larch3_workspace.hpp>
#include "rs_local_contributor_domain_internal.hpp"
#include "rs_local_contributor_ownership.hpp"
#include "rs_locus_trajectory_internal.hpp"
#include "native_writer_internal.hpp"
#include <string.h>

namespace ogi_phylo::larch3 {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
enum role : unsigned {controller,domain,observations,context,local_owner,scratch,primary,alternate,role_count};
struct timer {uint64_t& result;uint64_t start{clock_ns()};~timer(){result=clock_ns()-start;}};
bool valid_name(const char* name) noexcept {
  const auto letter=[](unsigned char c) noexcept {return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='_';};
  if(!name||!letter(static_cast<unsigned char>(*name)))return false;
  for(size_t i=0;name[i];++i)
    if(i>=63||(!letter(static_cast<unsigned char>(name[i]))&&(name[i]<'0'||name[i]>'9')))return false;
  return true;
}
resident_sample_budget observe(const memory_budget& memory) noexcept {
  return {memory.limit(),memory.current(),memory.peak(),memory.scratch_peak(),memory.allocation_count(),memory.tracked_copy_bytes()};
}
bool add(uint64_t& value,uint64_t amount,error& err) noexcept {
  return checked_add(value,amount,value)||fail(err,errc::overflow,value,"workspace local domain accounting overflows");
}
void role_limits(const workspace_options& options,uint64_t (&limits)[role_count]) noexcept {
  limits[controller]=limits[domain]=limits[local_owner]=options.controller_bytes;
  limits[observations]=limits[context]=options.working_bytes;limits[scratch]=options.score_bytes;
  limits[primary]=limits[alternate]=options.output_bytes;
}
bool role_reservation(const workspace_options& options,uint64_t& total,error& err) noexcept {
  total=0;uint64_t limits[role_count]{};role_limits(options,limits);
  for(const auto bytes:limits){
    if(!bytes)return fail(err,errc::resource_limit,0,"workspace local domain needs all eight positive held memory roles");
    if(!add(total,bytes,err))return false;
  }
  return true;
}
bool persistence_reservation(const workspace_options& options,uint64_t& total,error& err) noexcept {
  total=native_detail::writer_budget_bytes;
  if(!options.working_bytes||!options.score_bytes)
    return fail(err,errc::resource_limit,0,"workspace local persistence needs positive reload and IO roles");
  // QUERY borrows the already-reserved owner SCRATCH. Only these four distinct
  // providers add reservations during a synchronous persistence operation.
  return add(total,options.working_bytes,err)&&add(total,options.working_bytes,err)&&add(total,options.score_bytes,err);
}
void clamp_kernel(rs_context_limits& kernel,const workspace_options& options) noexcept {
  if(kernel.work.max_work>options.max_node_site_work)kernel.work.max_work=options.max_node_site_work;
  if(kernel.max_classes>options.max_active_sites)kernel.max_classes=options.max_active_sites;
  if(kernel.tile_classes>options.tile_sites)kernel.tile_classes=options.tile_sites;
}
void clamp_persistence(rs_chart_persistence_limits& limits,const workspace_options& options) noexcept {
  if(limits.work.max_work>options.max_node_site_work)limits.work.max_work=options.max_node_site_work;
  if(limits.max_bytes>options.input.max_input_bytes)limits.max_bytes=options.input.max_input_bytes;
  if(limits.max_record_bytes>limits.max_bytes)limits.max_record_bytes=limits.max_bytes;
}
template<class Owner> rs_local_domain_budgets budgets(Owner& owner) noexcept {
  return {&owner.providers[controller]->budget,&owner.providers[domain]->budget,&owner.providers[observations]->budget,
    &owner.providers[context]->budget,&owner.providers[local_owner]->budget,&owner.providers[scratch]->budget,
    &owner.providers[primary]->budget,&owner.providers[alternate]->budget};
}
template<class Owner> void observe_roles(const Owner& owner,resident_rs_local_domain_report& report) noexcept {
  for(unsigned i=0;i<role_count;++i)if(owner.providers[i])report.budgets[i]=observe(owner.providers[i]->budget);
}
struct persistence_observation {
  resident_rs_local_persistence_report& report;memory_budget* providers[5];
  ~persistence_observation(){for(unsigned i=0;i<5;++i)if(providers[i])report.temporary[i]=observe(*providers[i]);}
};
}

struct workspace::rs_local_domain_owner {
  char name[64]{};rs_fold_handle source{};rs_conditional_chart_builder_handle builder{};
  rs_budget_holder* providers[role_count]{};
  rs_local_domain value;
};

const char* workspace::rs_local_domain_name() const noexcept {return local_domain_?local_domain_->name:nullptr;}
bool workspace::valid_rs_local_domain(rs_local_domain_handle handle,error& err) const noexcept {
  return (handle.owner==this&&local_domain_&&handle.generation==local_domain_generation_)||
    fail(err,errc::invalid_graph,0,"invalid, foreign or stale workspace local domain handle");
}
bool workspace::rs_local_domain_uses_budget(const memory_budget* memory) const noexcept {
  if(!local_domain_)return false;
  for(const auto* provider:local_domain_->providers)if(provider&&memory==&provider->budget)return true;
  return false;
}
void workspace::clear_rs_local_domain() noexcept {
  if(local_domain_){
    auto* owner=local_domain_;local_domain_=nullptr;
    // Native owner/language/carrier teardown precedes every provider. A named
    // finished fold may independently keep its real backing holder nonempty.
    owner->~rs_local_domain_owner();memory_->deallocate(owner);
  }
  if(local_domain_generation_!=none)++local_domain_generation_;
  reclaim_rs_budgets();
}
bool workspace::allocate_rs_local_domain_owner(const char* name,rs_local_domain_owner*& out,error& err) noexcept {
  out=nullptr;uint64_t limits[role_count]{};role_limits(options_,limits);
  auto* allocation=memory_->allocate(sizeof(rs_local_domain_owner),err);if(!allocation)return false;
  auto* owner=::new(allocation) rs_local_domain_owner{};
  for(unsigned i=0;i<role_count;++i){
    auto* storage=memory_->allocate(sizeof(rs_budget_holder),err);
    if(!storage){owner->~rs_local_domain_owner();memory_->deallocate(owner);reclaim_rs_budgets();return false;}
    auto* provider=::new(storage) rs_budget_holder{limits[i],rs_budgets_};
    rs_budgets_=provider;owner->providers[i]=provider;
  }
  memcpy(owner->name,name,strlen(name)+1);out=owner;return true;
}
bool workspace::describe_rs_local_domain(resident_rs_local_domain_report& report,error& err) const noexcept {
  if(!local_domain_)return fail(err,errc::invalid_graph,0,"workspace local domain is unavailable");
  if(!local_domain_->value.inspect(report.domain,err))return false;
  report.handle={local_domain_generation_,this};report.source=local_domain_->source;report.builder=local_domain_->builder;
  observe_roles(*local_domain_,report);report.reserved_bytes=reserved_bytes();report.cancelled=report.domain.cancelled;return true;
}
bool workspace::lookup_rs_local_domain(const char* name,rs_local_domain_handle& result,error& err) const noexcept {
  if(!valid_name(name))return fail(err,errc::malformed,0,"invalid workspace local domain name");
  if(!local_domain_||strcmp(local_domain_->name,name))
    return fail(err,errc::invalid_graph,0,"unknown workspace local domain");
  result={local_domain_generation_,this};return true;
}
bool workspace::inspect_rs_local_domain(rs_local_domain_handle handle,resident_rs_local_domain_report& report,error& err) const noexcept {
  report={};return valid_rs_local_domain(handle,err)&&describe_rs_local_domain(report,err);
}

bool workspace::begin_rs_local_domain(const char* name,rs_conditional_chart_builder_handle builder,rs_fold_handle source,
    uint64_t seed,rs_locus_trajectory_limits policy,rs_local_domain_allowances allowances,rs_local_domain_handle& result,
    resident_rs_local_domain_report& report,error& err) noexcept {
  report={};report.source=source;report.builder=builder;timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(local_domain_)return fail(err,errc::invalid_graph,0,"a workspace local domain already exists");
  if(local_domain_generation_==none)return fail(err,errc::overflow,0,"workspace local domain generation exhausted");
  uint32_t unused{};if(!graph_slot(name,unused,err,false))return false;
  if(!valid_rs_conditional_chart_builder(builder,err))return false;
  if(!allowances.work_limit||allowances.work_limit>600000000000ULL||allowances.work_spent>allowances.work_limit||
     !allowances.persistence_limit||allowances.persistence_limit>600000000000ULL||allowances.persistence_spent>allowances.persistence_limit)
    return fail(err,errc::invalid_graph,0,"workspace local domain needs explicit cumulative W/P allowances");
  uint64_t extra{};if(!role_reservation(options_,extra,err)||!checked_add(reserved_bytes(),extra,report.reserved_bytes))
    return err.code!=errc::none?false:fail(err,errc::overflow,0,"workspace local provider overlap reservation overflows");
  if(!admission(extra,false,err))return false;
  clamp_kernel(policy.search.local.kernel,options_);
  if(policy.search.local.max_nodes>options_.max_search_nodes)policy.search.local.max_nodes=options_.max_search_nodes;
  if(policy.whole.max_leaves>options_.max_search_leaves)policy.whole.max_leaves=options_.max_search_leaves;
  const auto remaining=allowances.work_limit-allowances.work_spent;
  rs_local_domain_owner* staged{};if(!allocate_rs_local_domain_owner(name,staged,err))return false;
  report.attempted=true;staged->source=source;staged->builder=builder;
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{policy.search.local.kernel.cancellation,stop},workspace_stop{options_.cancellation,stop};
  policy.search.local.kernel.cancellation=cancellation.get_token();
  bool cancelled{};uint64_t preparation{};
  const bool begun=[&]() noexcept {
    const rs_conditional_chart_builder* legacy{};const rs_fold* carrier{};uint64_t primary_cut{};
    buffer<uint64_t> protected_cuts{staged->providers[scratch]->budget,true};
    const bool extracted=prepare_rs_local_domain_source(builder,source,legacy,carrier,primary_cut,protected_cuts,
      staged->providers[scratch]->budget,policy.search.local.kernel,remaining,preparation,cancelled,err);
    report.source_preparation_work=preparation;
    if(preparation>allowances.work_limit-allowances.work_spent||!add(allowances.work_spent,preparation,err))
      return fail(err,errc::overflow,preparation,"workspace local source preparation exceeded cumulative W");
    report.domain.allowances=allowances;report.domain.work=preparation;
    if(!extracted)return false;
    if(!legacy||!carrier)return fail(err,errc::invalid_graph,0,"workspace local source extraction omitted its current owners");
    const auto owned=budgets(*staged);
    const load_options output{.memory=owned.primary,.storage=options_.storage,.workers=1,
      .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    const bool initialized=staged->value.initialize(*legacy,*carrier,primary_cut,protected_cuts.data(),protected_cuts.size(),
      seed,policy,allowances,owned,output,report.domain,err);
    cancelled|=report.domain.cancelled;
    if(!initialized)return false;
    if(cancellation.stop_requested()){
      cancelled=true;return fail(err,errc::resource_limit,report.domain.work,"workspace local begin cancelled before publication");
    }
    return true;
  }();
  observe_roles(*staged,report);report.cancelled=cancelled;
  if(!begun){
    staged->~rs_local_domain_owner();memory_->deallocate(staged);reclaim_rs_budgets();
    for(auto& budget:report.budgets)budget.current_bytes=0;
    report.domain.ready=report.domain.retained=report.domain.published=false;return false;
  }
  local_domain_=staged;result={local_domain_generation_,this};report.handle=result;
  report.published=report.domain.published=true;return true;
}

rs_local_spr_outcome workspace::advance_rs_local_domain(rs_local_domain_handle handle,uint64_t maximum,
    resident_rs_local_domain_report& report,error& err,ogi::stop_token caller) noexcept {
  report={};timer elapsed{report.total_ns};
  if(!valid_rs_local_domain(handle,err))return rs_local_spr_outcome::unavailable;
  if(!describe_rs_local_domain(report,err))return rs_local_spr_outcome::unavailable;
  report.attempted=true;const auto reservation=reserved_bytes();
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{caller,stop},workspace_stop{options_.cancellation,stop};
  const auto outcome=local_domain_->value.advance(maximum,report.domain,err,cancellation.get_token());
  observe_roles(*local_domain_,report);
  report.published=report.domain.published;report.cancelled=report.domain.cancelled;report.reserved_bytes=reservation;
  return outcome;
}
rs_scaffold_outcome workspace::query_rs_local_domain(rs_local_domain_handle handle,uint64_t expected_revision,
    rs_chart_session_limits limits,resident_rs_local_query_report& report,error& err,ogi::stop_token caller) noexcept {
  report={};timer elapsed{report.common.total_ns};
  if(!valid_rs_local_domain(handle,err)||!describe_rs_local_domain(report.common,err))
    return rs_scaffold_outcome::unavailable;
  report.query.domain=report.common.domain;report.query.retained=report.common.domain.retained;
  if(!local_domain_->value.inspect_query(report.query.summary,err))return rs_scaffold_outcome::unavailable;
  rs_local_query_basis basis{};
  if(!local_domain_->value.query_basis(basis,err))return rs_scaffold_outcome::unavailable;
  if(basis.revision!=expected_revision){
    report.query.stale=true;
    fail(err,errc::invalid_graph,expected_revision,"workspace local query expected revision is stale");
    return rs_scaffold_outcome::unavailable;
  }
  // The native secondary output substitutes the existing empty CONTEXT role.
  // It adds no aggregate reservation and cannot outlive this synchronous call.
  if(!admission(0,false,err))return rs_scaffold_outcome::unavailable;
  const auto reservation=reserved_bytes();clamp_kernel(limits.family.kernel,options_);
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{caller,stop},request_stop{limits.family.kernel.cancellation,stop},
    workspace_stop{options_.cancellation,stop};
  limits.family.kernel.cancellation=cancellation.get_token();
  auto outcome=local_domain_->value.query_and_adopt(basis,limits,report.query,err,cancellation.get_token());
  error observed{};
  if(!local_domain_->value.inspect(report.common.domain,observed)||
     !local_domain_->value.inspect_query(report.query.summary,observed)){
    if(err.code==errc::none)err=observed;
    outcome=rs_scaffold_outcome::unavailable;
  }
  report.query.domain=report.common.domain;
  report.query.retained=report.common.domain.retained;
  observe_roles(*local_domain_,report.common);
  report.common.attempted=report.query.attempted;report.common.published=report.query.published;
  report.common.cancelled=report.query.cancelled;report.common.reserved_bytes=reservation;
  return outcome;
}
bool workspace::inspect_rs_local_query(rs_local_domain_handle handle,rs_local_query_summary& report,error& err) const noexcept {
  report={};return valid_rs_local_domain(handle,err)&&local_domain_->value.inspect_query(report,err);
}
bool workspace::inspect_rs_local_domain_locus(rs_local_domain_handle handle,uint64_t locus,rs_local_locus_metrics& report,error& err) const noexcept {
  return valid_rs_local_domain(handle,err)&&local_domain_->value.inspect_locus(locus,report,err);
}
bool workspace::inspect_rs_local_domain_locus_member(rs_local_domain_handle handle,uint64_t locus,uint64_t ordinal,uint64_t& result,error& err) const noexcept {
  return valid_rs_local_domain(handle,err)&&local_domain_->value.inspect_locus_member(locus,ordinal,result,err);
}
bool workspace::rs_local_domain_changed_member_count(rs_local_domain_handle handle,uint64_t locus,uint64_t part,uint64_t& result,error& err) const noexcept {
  return valid_rs_local_domain(handle,err)&&local_domain_->value.changed_member_count(locus,part,result,err);
}
bool workspace::inspect_rs_local_domain_changed_member(rs_local_domain_handle handle,uint64_t locus,uint64_t part,uint64_t ordinal,
    uint64_t& result,error& err) const noexcept {
  return valid_rs_local_domain(handle,err)&&local_domain_->value.inspect_changed_member(locus,part,ordinal,result,err);
}

bool workspace::checkpoint_rs_local_domain(rs_local_domain_handle handle,const char* path,rs_chart_persistence_limits limits,
    resident_rs_local_persistence_report& report,error& err) noexcept {
  report={};timer elapsed{report.common.total_ns};
  if(!valid_rs_local_domain(handle,err))return false;
  if(!describe_rs_local_domain(report.common,err))return false;
  uint64_t extra{},reservation{};
  if(!persistence_reservation(options_,extra,err)||!checked_add(reserved_bytes(),extra,reservation))
    return err.code!=errc::none?false:fail(err,errc::overflow,0,"workspace local checkpoint reservation overflows");
  report.common.reserved_bytes=reservation;if(!admission(extra,false,err))return false;
  clamp_persistence(limits,options_);
  memory_budget writer{native_detail::writer_budget_bytes},reload_graph{options_.working_bytes},reload_fold{options_.working_bytes},io{options_.score_bytes};
  auto& query=local_domain_->providers[scratch]->budget;
  persistence_observation observed{report,{&writer,&reload_graph,&reload_fold,&query,&io}};
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,stop},workspace_stop{options_.cancellation,stop};limits.cancellation=cancellation.get_token();
  report.common.attempted=true;
  const bool saved=local_domain_->value.checkpoint(path,{&writer,&reload_graph,&reload_fold,&query},io,limits,report.persistence,err);
  if(report.persistence.domain.ready)report.common.domain=report.persistence.domain;
  observe_roles(*local_domain_,report.common);
  report.common.reserved_bytes=reservation;report.common.published=report.persistence.published;
  report.common.cancelled=report.persistence.cancelled;return saved;
}
bool workspace::restore_rs_local_domain(const char* name,const char* path,rs_chart_persistence_limits limits,
    uint64_t& extra_persistence_work,rs_local_domain_handle& result,resident_rs_local_persistence_report& report,error& err) noexcept {
  report={};timer elapsed{report.common.total_ns};reclaim_rs_budgets();
  if(local_domain_)return fail(err,errc::invalid_graph,0,"a workspace local domain already exists");
  if(local_domain_generation_==none)return fail(err,errc::overflow,0,"workspace local domain generation exhausted");
  uint32_t unused{};if(!graph_slot(name,unused,err,false))return false;
  uint64_t extra{},transient{},reservation{};
  if(!role_reservation(options_,extra,err)||!persistence_reservation(options_,transient,err)||!add(extra,transient,err)||
     !checked_add(reserved_bytes(),extra,reservation))
    return err.code!=errc::none?false:fail(err,errc::overflow,0,"workspace local restore overlap reservation overflows");
  report.common.reserved_bytes=reservation;if(!admission(extra,false,err))return false;
  clamp_persistence(limits,options_);rs_local_domain_owner* staged{};
  if(!allocate_rs_local_domain_owner(name,staged,err))return false;
  memory_budget writer{native_detail::writer_budget_bytes},reload_graph{options_.working_bytes},reload_fold{options_.working_bytes},io{options_.score_bytes};
  auto& query=staged->providers[scratch]->budget;
  persistence_observation observed{report,{&writer,&reload_graph,&reload_fold,&query,&io}};
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,stop},workspace_stop{options_.cancellation,stop};limits.cancellation=cancellation.get_token();
  const auto owned=budgets(*staged);
  const load_options output{.memory=owned.primary,.storage=options_.storage,.workers=1,
    .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
  report.common.attempted=true;
  const bool restored=staged->value.restore(path,owned,output,{&writer,&reload_graph,&reload_fold,&query},io,
    limits,extra_persistence_work,report.persistence,err);
  report.extra_persistence_work=extra_persistence_work;observe_roles(*staged,report.common);
  if(!restored){
    // Observe QUERY before reclaiming its holder. The other providers are
    // synchronous stack owners and remain alive for OBSERVED's destructor.
    report.temporary[3]=observe(query);observed.providers[3]=nullptr;
    staged->~rs_local_domain_owner();memory_->deallocate(staged);reclaim_rs_budgets();
    for(auto& budget:report.common.budgets)budget.current_bytes=0;
    report.temporary[3].current_bytes=0;
    report.common.cancelled=report.persistence.cancelled;return false;
  }
  local_domain_=staged;result={local_domain_generation_,this};
  report.common.handle=result;report.common.domain=report.persistence.domain;report.common.reserved_bytes=reservation;
  report.common.published=true;report.common.cancelled=report.persistence.cancelled;return true;
}

bool workspace::finish_rs_local_domain(const char* name,rs_local_domain_handle handle,rs_fold_handle& result,
    resident_rs_local_domain_report& report,error& err) noexcept {
  report={};timer elapsed{report.total_ns};
  if(!valid_rs_local_domain(handle,err))return false;
  if(!describe_rs_local_domain(report,err))return false;
  uint32_t slot{};if(!graph_slot(name,slot,err)||!admission(0,false,err))return false;
  const auto* carrier=local_domain_->value.carrier_view(err);if(!carrier)return false;
  auto* provider=rs_fold_backing_budget(*carrier,err);if(!provider)return false;
  auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;
  auto* value=::new(allocation) rs_fold{};report.attempted=true;
  const bool finished=local_domain_->value.finish(*value,report.domain,err);
  if(!finished||options_.cancellation.stop_requested()){
    if(finished)fail(err,errc::resource_limit,0,"workspace local finish cancelled before publication");
    value->~rs_fold();memory_->deallocate(value);report.cancelled=finished;return false;
  }
  auto& object=objects_[slot];memcpy(object.name,name,strlen(name)+1);
  object.fold=value;object.private_budget=provider;object.kind=object_kind::rs_fold;object.load_number=0;
  result={slot,object.generation,this};report.result=result;
  report.reserved_bytes=reserved_bytes();report.published=true;return true;
}
bool workspace::drop_rs_local_domain(rs_local_domain_handle handle,error& err) noexcept {
  if(!valid_rs_local_domain(handle,err))return false;
  clear_rs_local_domain();return true;
}

bool workspace::inspect_rs_local_domain_retirement(rs_local_domain_handle handle,rs_context_limits limits,
    resident_rs_local_retirement_report& report,error& err) noexcept {
  report={};report.handle=handle;
  if(!valid_rs_local_domain(handle,err))return false;
  rs_local_domain_metrics current{};if(!local_domain_->value.inspect(current,err))return false;
  if(current.allowances.persistence_spent>current.allowances.persistence_limit)
    return fail(err,errc::invalid_graph,0,"workspace local persistence allowance is inconsistent");
  const auto available=current.allowances.persistence_limit-current.allowances.persistence_spent;
  clamp_kernel(limits,options_);if(limits.work.max_work>available)limits.work.max_work=available;
  auto& query=local_domain_->providers[scratch]->budget;const auto before=query.tracked_copy_bytes();
  report.reserved_bytes=reserved_bytes();
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,stop},workspace_stop{options_.cancellation,stop};limits.cancellation=cancellation.get_token();
  const bool complete=[&]() noexcept {
    const auto* carrier=local_domain_->value.carrier_view(err);if(!carrier)return false;
    buffer<const rs_fold*> roots{query,true};
    buffer<rs_local_contributor_detail::backing_record> own{query,true},all{query,true};
    const rs_fold* current_roots[]{carrier};
    if(!rs_locus_trajectory_detail::access::observe_backings(current_roots,1,query,own,limits,report.work,report.cancelled,err))return false;
    for(const auto& backing:own)if(backing.topology_bearing)++report.current_root_topologies;
    rs_context_detail::meter work{limits,report.work,report.cancelled,err};
    if(!work.take()||!roots.push(carrier,err))return false;
    query.note_copy(sizeof(rs_fold*));
    if(!collect_rs_local_retirement_roots(roots,query,limits,report.work,report.cancelled,err))return false;
    report.root_handles=roots.size();
    if(!rs_locus_trajectory_detail::access::observe_backings(roots.data(),roots.size(),query,all,limits,report.work,report.cancelled,err))return false;
    report.backing_records=all.size();
    for(size_t i=0;i<all.size();++i){
      if(!work.take())return false;
      const auto& backing=all[i];
      if(backing.topology_bearing){++report.all_root_topologies;if(!add(report.topology_record_capacity_bytes,backing.record_capacity_bytes,err))return false;}
      bool seen=false;
      for(size_t j=0;j<i;++j){if(!work.take())return false;if(all[j].provider==backing.provider){seen=true;break;}}
      if(!seen&&!add(report.provider_current_bytes,backing.provider_owned_bytes,err))return false;
    }
    if(report.all_root_topologies<report.current_root_topologies)
      return fail(err,errc::invalid_graph,0,"workspace local backing inventory omits the current carrier graph");
    report.extra_topologies=report.all_root_topologies-report.current_root_topologies;
    return work.take(0);
  }();
  report.copy_bytes=query.tracked_copy_bytes()-before;
  error charged{};const bool accounted=rs_local_domain_access::charge_persistence(local_domain_->value,report.work,charged);
  if(!accounted&&err.code==errc::none)err=charged;
  report.completed=complete&&accounted;return report.completed;
}
} // namespace ogi_phylo::larch3
