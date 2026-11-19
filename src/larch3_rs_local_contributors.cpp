#include <ogi_phylo/larch3_workspace.hpp>
#include <ogi_phylo/larch3_rs_refinement.hpp>
#include <ogi_phylo/larch3_rs_induced.hpp>
#include <ogi_phylo/larch3_rs_induced_optimize.hpp>
#include "rs_local_contributor_domain_internal.hpp"
#include "rs_local_contributor_ownership.hpp"
#include "rs_locus_trajectory_internal.hpp"
#include "rs_local_experiment_internal.hpp"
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
uint64_t minimum(uint64_t a,uint64_t b) noexcept{return a<b?a:b;}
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
  report.experiment_original=owner.original;report.construction_available=owner.construction.usable();
  report.experiment_from_original=report.construction_available;
}
bool prepared_basis(rs_local_domain& domain,uint64_t revision,rs_local_prepared_metrics& report,
    rs_local_query_basis& basis,error& err) noexcept {
  if(!domain.query_basis(basis,err))return false;
  if(basis.revision==revision)return true;
  if(!domain.inspect_prepared_refinement(report,err))return false;
  report.stale=true;
  return fail(err,errc::invalid_graph,revision,"workspace prepared refinement expected revision is stale");
}
template<class Owner> bool observe_prepared(Owner& owner,resident_rs_local_prepared_report& report,error& err) noexcept {
  error observed{};const bool inspected=owner.value.inspect(report.common.domain,observed);
  if(!inspected&&err.code==errc::none)err=observed;
  report.prepared.domain=report.common.domain;observe_roles(owner,report.common);
  report.common.attempted=report.prepared.attempted;report.common.published=report.prepared.published;
  report.common.cancelled=report.prepared.cancelled;return inspected;
}
struct persistence_observation {
  resident_rs_local_persistence_report& report;memory_budget* providers[5];
  ~persistence_observation(){for(unsigned i=0;i<5;++i)if(providers[i])report.temporary[i]=observe(*providers[i]);}
};
bool map_experiment_preorder(const rs_fold& carrier,const detail::conditional_preorder_spec* input,size_t count,
    memory_budget& query,buffer<rs_conditional_port_spec>& mapped,rs_context_detail::meter& work) noexcept {
  if(!count)return work.take(0);
  if(!input)return fail(work.err,errc::invalid_graph,0,"local experiment PLAN is absent");
  const auto nodes=carrier.node_count();
  if(!nodes||nodes>__SIZE_MAX__/sizeof(uint64_t)||count>__SIZE_MAX__/sizeof(rs_conditional_port_spec))
    return fail(work.err,errc::resource_limit,count,"local experiment PLAN mapping exceeds address space");
  buffer<uint64_t> preorder{query,true},pending{query,true};
  if(!work.take()||!preorder.reserve(size_t(nodes),work.err)||!pending.reserve(size_t(nodes),work.err)||
     !mapped.reserve(count,work.err))return false;
  const auto push=[&](uint64_t id) noexcept {
    if(!work.take()||!pending.push(id,work.err))return false;
    query.note_copy(sizeof(uint64_t));return true;
  };
  if(!push(carrier.root()))return false;
  while(!pending.empty()){
    if(!work.take())return false;
    const auto id=pending[pending.size()-1];pending.pop();const auto* node=carrier.node(id);
    if(!node||preorder.size()>=nodes)return fail(work.err,errc::invalid_graph,id,"local experiment PLAN carrier walk is invalid");
    if(!preorder.push(id,work.err))return false;
    query.note_copy(sizeof(uint64_t));
    if(node->logical_leaf==none){
      if(!work.take())return false;
      if(node->partition_count!=1)return fail(work.err,errc::unsupported,id,"local experiment PLAN needs fixed binary forms");
      const auto* part=carrier.partition(node->partitions_begin);
      if(!part||part->slot_count!=2)return fail(work.err,errc::unsupported,id,"local experiment PLAN needs binary partitions");
      uint64_t children[2]{};
      for(unsigned side=0;side<2;++side){
        if(!work.take())return false;
        const auto* slot=carrier.slot(part->slots_begin+side);
        if(!slot||slot->alternative_count!=1)return fail(work.err,errc::unsupported,id,"local experiment PLAN source has choices");
        children[side]=carrier.alternative(slot->alternatives_begin);
        if(children[side]>=id||!carrier.node(children[side]))
          return fail(work.err,errc::invalid_graph,id,"local experiment PLAN child order is invalid");
      }
      if(!push(children[1])||!push(children[0]))return false;
    }
  }
  if(preorder.size()!=nodes)return fail(work.err,errc::invalid_graph,preorder.size(),"local experiment PLAN carrier coverage differs");
  for(size_t i=0;i<count;++i){
    if(!work.take())return false;
    if(input[i].preorder>=preorder.size()||uint64_t(input[i].role)>1)
      return fail(work.err,errc::invalid_graph,input[i].preorder,"local experiment PLAN preorder or role is invalid");
    if(!mapped.push({preorder[size_t(input[i].preorder)],input[i].role},work.err))return false;
    query.note_copy(sizeof(rs_conditional_port_spec));
  }
  return work.take(0);
}
}

struct workspace::rs_local_domain_owner {
  char name[64]{};rs_fold_handle source{};rs_conditional_chart_builder_handle builder{};
  object_handle original{};
  rs_budget_holder* providers[role_count]{};
  buffer<rs_budget_holder*> source_providers;
  rs_local_construction construction;
  rs_local_domain value;
  ~rs_local_domain_owner(){
    // Native backing/observation release callbacks run before their external
    // providers can become reclaimable. Retained construction is destroyed
    // after VALUE and before the workspace can reclaim any provider.
    value.reset();
    for(auto* provider:source_providers)--provider->leases;
  }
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
bool workspace::inspect_rs_local_domain_trials(rs_local_domain_handle handle,rs_local_trial_accounting& report,error& err) const noexcept {
  return valid_rs_local_domain(handle,err)&&local_domain_->value.inspect_trials(report,err);
}
bool workspace::inspect_rs_local_domain_language(rs_local_domain_handle handle,rs_conditional_chart_metrics& report,error& err) const noexcept {
  err={};if(!valid_rs_local_domain(handle,err))return false;
  const auto* language=local_domain_->value.language_view(err);rs_conditional_chart_metrics staged{};
  if(!language||!language->inspect(staged,err))return false;
  report=staged;return true;
}
bool workspace::inspect_rs_local_domain_language_port(rs_local_domain_handle handle,uint64_t ordinal,
    rs_conditional_port_metrics& report,error& err) const noexcept {
  err={};if(!valid_rs_local_domain(handle,err))return false;
  const auto* language=local_domain_->value.language_view(err);rs_conditional_port_metrics staged{};
  if(!language||!language->inspect_port(ordinal,staged,err))return false;
  report=staged;return true;
}
bool workspace::inspect_rs_local_domain_language_view(rs_local_domain_handle handle,void* context,
    void (*inspect)(void*,const rs_conditional_chart_builder&) noexcept,error& err) const noexcept {
  err={};if(!valid_rs_local_domain(handle,err))return false;
  if(!inspect)return fail(err,errc::invalid_graph,0,"local domain language inspection needs a callback");
  const auto* language=local_domain_->value.language_view(err);rs_conditional_chart_metrics staged{};
  if(!language||!language->inspect(staged,err))return false;
  inspect(context,*language);return true;
}
bool workspace::inspect_rs_local_domain_construction_view(rs_local_domain_handle handle,void* context,
    void (*inspect)(void*,const rs_local_construction&) noexcept,error& err) const noexcept {
  err={};if(!valid_rs_local_domain(handle,err))return false;
  if(!inspect)return fail(err,errc::invalid_graph,0,"local construction inspection needs a callback");
  if(!local_domain_->construction.usable())
    return fail(err,errc::unsupported,0,"original local construction provenance is unavailable");
  inspect(context,local_domain_->construction);return true;
}
bool workspace::inspect_rs_local_domain_policy(rs_local_domain_handle handle,rs_locus_trajectory_limits& policy,
    rs_local_experiment_geometry& geometry,error& err) const noexcept {
  policy={};geometry={};return valid_rs_local_domain(handle,err)&&local_domain_->value.inspect_policy(policy,geometry,err);
}

bool workspace::begin_rs_local_carved_experiment(const char* name,object_handle original,
    rs_normalization normalization,rs_chart_band band,uint64_t seed,rs_locus_trajectory_limits policy,
    rs_local_domain_allowances allowances,rs_local_domain_handle& result,
    rs_local_construction_metrics& construction_report,resident_rs_local_domain_report& report,error& err) noexcept {
  construction_report={};construction_report.band=band;construction_report.normalization.normalization=normalization;
  report={};result={};err={};report.experiment_original=original;report.experiment_from_original=true;
  report.domain.allowances=allowances;timer elapsed{report.total_ns};reclaim_rs_budgets();
  const auto entry_work=allowances.work_spent;
  if(local_domain_generation_==none||(local_domain_&&local_domain_generation_==none-1))
    return fail(err,errc::overflow,0,"workspace local domain generation exhausted");
  uint32_t unused{};if(!graph_slot(name,unused,err,false))return false;
  const auto* source=graph_view(original,err);if(!source)return false;
  // Native loads and raw MAT/text imports use different owned object kinds.
  // Neither kind proves original-observation provenance: the caller still
  // supplies its selected original TREE, before Fitch/merge/sample rewriting.
  const auto source_kind=objects_[original.slot].kind;
  if(source_kind!=object_kind::loaded_dag&&source_kind!=object_kind::imported_tree)
    return fail(err,errc::unsupported,0,"carved experiment requires an original native-load or raw tree-import source");
  // Explicit-binary currently restores validated saved checkpoint provenance;
  // it is not a raw-import normalization path in rs_local_construction.
  if(normalization==rs_normalization::explicit_binary)
    return fail(err,errc::unsupported,0,"carved experiment raw construction needs comb normalization; explicit-binary graph intake uses validated checkpoint restoration");
  if(normalization!=rs_normalization::lexical_left_comb&&normalization!=rs_normalization::input_order_left_comb)
    return fail(err,errc::unsupported,0,"carved experiment normalization is unsupported");
  const auto profile=rs_local_contributor_detail::experiment_profile(policy.experiment);
  if(!profile.known||(policy.experiment!=rs_locus_experiment_kind::legacy&&!profile.fresh))
    return fail(err,errc::unsupported,0,"carved experiment needs a legacy or named fresh policy");
  if(!allowances.work_limit||allowances.work_limit>profile.cumulative_work||allowances.work_spent>allowances.work_limit||
     !allowances.persistence_limit||allowances.persistence_limit>profile.cumulative_work||allowances.persistence_spent>allowances.persistence_limit)
    return fail(err,errc::invalid_graph,0,"carved experiment needs explicit cumulative W/P allowances");
  clamp_kernel(policy.search.local.kernel,options_);
  if(policy.search.local.max_nodes>options_.max_search_nodes)policy.search.local.max_nodes=options_.max_search_nodes;
  if(policy.whole.max_leaves>options_.max_search_leaves)policy.whole.max_leaves=options_.max_search_leaves;
  rs_local_experiment_geometry geometry{};
  if(!rs_local_contributor_detail::policy_geometry(policy,geometry,err))return false;
  uint64_t extra{},reservation{};
  if(!role_reservation(options_,extra,err)||!checked_add(reserved_bytes(),extra,reservation))
    return err.code!=errc::none?false:fail(err,errc::overflow,0,"carved experiment overlap reservation overflows");
  report.reserved_bytes=reservation;if(!admission(extra,false,err))return false;
  rs_local_domain_owner* staged{};if(!allocate_rs_local_domain_owner(name,staged,err))return false;
  staged->original=original;const auto owned=budgets(*staged);report.attempted=true;
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{policy.search.local.kernel.cancellation,stop},workspace_stop{options_.cancellation,stop};
  policy.search.local.kernel.cancellation=cancellation.get_token();bool cancelled{};
  // Each bounded phase uses the held kernel ceiling. The complete new-owner
  // operation additionally fits the native 600-billion ceiling and existing W.
  const auto operation_limit=rs_local_contributor_detail::experiment_work_ceiling;
  const auto remaining=[&]() noexcept {
    auto kernel=policy.search.local.kernel;
    const auto used=allowances.work_spent-entry_work;
    kernel.work.max_work=minimum(kernel.work.max_work,allowances.work_limit-allowances.work_spent);
    kernel.work.max_work=minimum(kernel.work.max_work,used<=operation_limit?operation_limit-used:0);
    return kernel;
  };
  const auto absorb=[&](uint64_t amount) noexcept {
    const auto used=allowances.work_spent-entry_work;
    if(used>operation_limit||amount>operation_limit-used||amount>allowances.work_limit-allowances.work_spent)
      return fail(err,errc::overflow,amount,"carved experiment phase exceeded paid W");
    allowances.work_spent+=amount;report.domain.allowances=allowances;return true;
  };
  const bool begun=[&]() noexcept {
    // Publication/retirement control is paid before fallible construction.
    uint64_t control{};auto kernel=remaining();rs_context_detail::meter work{kernel,control,cancelled,err};
    const bool controlled=work.take(2);if(!absorb(control)||!controlled)return false;
    const load_options observation_options{.memory=owned.observations,.storage=options_.storage,.workers=1,
      .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    const bool constructed=staged->construction.initialize(*source,observation_options,normalization,band,
      remaining(),construction_report,err);
    report.source_preparation_work=construction_report.work;report.experiment_preparation=construction_report.normalization;
    report.experiment_verification=construction_report.identity;cancelled|=construction_report.cancelled;
    if(!absorb(construction_report.work)||!constructed)return false;
    if(construction_report.no_ports)
      return fail(err,errc::unsupported,0,"original closed-clade carve has no eligible proper PLAN part");
    const auto* carrier=staged->construction.carrier_view();
    if(!carrier||carrier->node_count()>policy.search.local.max_nodes)
      return fail(err,errc::resource_limit,carrier?carrier->node_count():0,"carved experiment exceeds held source-node policy");
    const load_options output{.memory=owned.primary,.storage=options_.storage,.workers=1,
      .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    rs_local_domain_metrics initialized{};bool converted{};
    if(policy.experiment==rs_locus_experiment_kind::legacy){
      // The existing legacy converter consumes a whole-source conditional
      // language. Zero donors retain exactly this carrier and its carved PLAN.
      rs_conditional_chart_builder bootstrap;rs_part_family_limits limits{};limits.kernel=remaining();
      rs_conditional_chart_update_metrics built{};
      const bool ready=bootstrap.initialize(*carrier,nullptr,0,staged->construction.plan(),staged->construction.plan_count(),
        band,*owned.domain,*owned.scratch,limits,built,err);
      cancelled|=built.update.cancelled;
      const bool charged=absorb(built.update.work);
      if(ready&&charged){
        // Legacy cumulative W itself is at most the operation ceiling. Keep
        // the requested held phase policy for future operations; initialization
        // already clips each phase against its actual remaining cumulative W.
        converted=staged->value.initialize(bootstrap,*carrier,staged->construction.primary_cut(),nullptr,0,seed,
          policy,allowances,owned,output,initialized,err);
      }
      bootstrap.reset();
      if(!ready||!charged)return false;
    }else converted=rs_local_domain_access::initialize_experiment(staged->value,*carrier,
      staged->construction.plan(),staged->construction.plan_count(),band,staged->construction.primary_cut(),nullptr,0,
      seed,policy,allowances,owned,output,initialized,err,entry_work,operation_limit);
    if(!initialized.allowances.work_limit)initialized.allowances=allowances;
    report.domain=initialized;cancelled|=initialized.cancelled;
    if(initialized.allowances.work_limit!=allowances.work_limit||initialized.allowances.persistence_limit!=allowances.persistence_limit||
       initialized.allowances.work_spent<allowances.work_spent||initialized.allowances.work_spent>allowances.work_limit||
       initialized.allowances.work_spent-entry_work>operation_limit||initialized.allowances.persistence_spent!=allowances.persistence_spent)
      return fail(err,errc::overflow,0,"carved experiment initializer changed cumulative allowances");
    allowances=initialized.allowances;
    if(!converted)return false;
    if(cancellation.stop_requested()){
      cancelled=true;return fail(err,errc::resource_limit,allowances.work_spent,"carved experiment cancelled before publication");
    }
    return true;
  }();
  report.domain.allowances=allowances;report.domain.work=allowances.work_spent-entry_work;
  memory_budget* roles[]{owned.controller,owned.domain,owned.observations,owned.context,owned.local_owner,
    owned.scratch,owned.primary,owned.alternate};
  uint64_t copies{};bool copies_ok=true;
  for(auto* provider:roles)if(!add(copies,provider->tracked_copy_bytes(),err)){copies_ok=false;break;}
  report.experiment_copy_bytes=copies;report.cancelled=cancelled||cancellation.stop_requested();
  if(report.cancelled&&err.code==errc::none)
    fail(err,errc::resource_limit,allowances.work_spent,"carved experiment cancelled before publication");
  if(begun&&owned.scratch->current())fail(err,errc::invalid_graph,0,"carved experiment scratch did not drain");
  if(!begun||!copies_ok||err.code!=errc::none||report.cancelled){
    staged->~rs_local_domain_owner();memory_->deallocate(staged);
    for(unsigned i=0;i<role_count;++i)report.budgets[i]=observe(*roles[i]);
    report.experiment_temporary[3]=observe(*owned.scratch);
    report.domain.controller_current_bytes=report.budgets[controller].current_bytes;
    report.domain.domain_current_bytes=report.budgets[domain].current_bytes;
    report.domain.outcome=rs_local_spr_outcome::unavailable;report.domain.stop_error=err;
    report.domain.cancelled=report.cancelled;report.domain.ready=report.domain.retained=report.domain.published=false;
    reclaim_rs_budgets();return false;
  }
  auto* previous=local_domain_;local_domain_=staged;
  if(previous){++local_domain_generation_;previous->~rs_local_domain_owner();memory_->deallocate(previous);
    report.experiment_replaced_owner=true;}
  result={local_domain_generation_,this};report.handle=result;report.published=report.domain.published=true;
  report.construction_available=true;observe_roles(*staged,report);report.experiment_temporary[3]=observe(*owned.scratch);
  reclaim_rs_budgets();return true;
}

bool workspace::begin_rs_local_experiment(const char* name,const char* pb_path,const rs_conditional_port_spec* plan,
    size_t plan_count,rs_chart_band band,uint64_t primary_cut,uint64_t seed,rs_locus_trajectory_limits policy,
    rs_local_domain_allowances allowances,rs_local_domain_handle& result,resident_rs_local_domain_report& report,error& err) noexcept {
  return begin_rs_local_experiment_impl(name,pb_path,plan,nullptr,plan_count,band,primary_cut,seed,policy,allowances,result,report,err);
}
bool workspace::begin_rs_local_experiment_preorder(const char* name,const char* pb_path,
    const detail::conditional_preorder_spec* plan,size_t plan_count,rs_chart_band band,uint64_t primary_cut,
    uint64_t seed,rs_locus_trajectory_limits policy,rs_local_domain_allowances allowances,rs_local_domain_handle& result,
    resident_rs_local_domain_report& report,error& err) noexcept {
  return begin_rs_local_experiment_impl(name,pb_path,nullptr,plan,plan_count,band,primary_cut,seed,policy,allowances,result,report,err);
}
bool workspace::begin_rs_local_experiment_from_fold(const char* name,rs_fold_handle source,
    const rs_conditional_port_spec* plan,size_t plan_count,rs_chart_band band,uint64_t primary_cut,uint64_t seed,
    rs_locus_trajectory_limits policy,rs_local_domain_allowances allowances,rs_local_domain_handle& result,
    resident_rs_local_domain_report& report,error& err) noexcept {
  return begin_rs_local_experiment_from_fold_impl(name,source,plan,nullptr,plan_count,band,primary_cut,seed,
    policy,allowances,result,report,err);
}
bool workspace::begin_rs_local_experiment_from_fold_preorder(const char* name,rs_fold_handle source,
    const detail::conditional_preorder_spec* plan,size_t plan_count,rs_chart_band band,uint64_t primary_cut,uint64_t seed,
    rs_locus_trajectory_limits policy,rs_local_domain_allowances allowances,rs_local_domain_handle& result,
    resident_rs_local_domain_report& report,error& err) noexcept {
  return begin_rs_local_experiment_from_fold_impl(name,source,nullptr,plan,plan_count,band,primary_cut,seed,
    policy,allowances,result,report,err);
}
bool workspace::begin_rs_local_scaffold_experiment(const char* name,rs_fold_handle source,
    rs_scaffold_nni_spec spec,const rs_conditional_port_spec* plan,size_t plan_count,rs_chart_band band,
    uint64_t primary_cut,uint64_t seed,rs_locus_trajectory_limits policy,rs_local_domain_allowances allowances,
    rs_scaffold_nni_limits limits,rs_local_domain_handle& result,resident_rs_local_scaffold_report& report,
    error& err) noexcept {
  report={};policy.experiment=rs_locus_experiment_kind::scaffold;
  const bool begun=begin_rs_local_experiment_from_fold_impl(name,source,plan,nullptr,plan_count,band,primary_cut,seed,
    policy,allowances,result,report.common,err,&spec,&limits,&report.scaffold);
  report.scaffold.published=report.common.published;
  return begun;
}
bool workspace::begin_rs_local_scaffold_spr_experiment(const char* name,rs_fold_handle source,
    rs_scaffold_spr_spec spec,const rs_conditional_port_spec* plan,size_t plan_count,rs_chart_band band,
    uint64_t primary_cut,uint64_t seed,rs_locus_trajectory_limits policy,rs_local_domain_allowances allowances,
    rs_scaffold_spr_limits limits,rs_local_domain_handle& result,resident_rs_local_scaffold_report& report,
    error& err) noexcept {
  report={};policy.experiment=rs_locus_experiment_kind::scaffold;
  const rs_scaffold_nni_limits shared{limits.kernel,limits.max_atoms,limits.max_neighborhoods,limits.max_candidates,limits.retain};
  const bool begun=begin_rs_local_experiment_from_fold_impl(name,source,plan,nullptr,plan_count,band,primary_cut,seed,
    policy,allowances,result,report.common,err,&spec,&shared,&report.scaffold,true);
  report.scaffold.published=report.common.published;return begun;
}
bool workspace::begin_rs_local_experiment_from_fold_impl(const char* name,rs_fold_handle source,
    const rs_conditional_port_spec* plan,const detail::conditional_preorder_spec* preorder_plan,size_t plan_count,
    rs_chart_band band,uint64_t primary_cut,uint64_t seed,rs_locus_trajectory_limits policy,
    rs_local_domain_allowances allowances,rs_local_domain_handle& result,resident_rs_local_domain_report& report,
    error& err,const rs_scaffold_nni_spec* scaffold_spec,const rs_scaffold_nni_limits* scaffold_limits,
    rs_local_scaffold_metrics* scaffold_report,bool rooted_spr) noexcept {
  report={};result={};err={};report.source=source;report.experiment_from_fold=true;report.domain.allowances=allowances;
  timer elapsed{report.total_ns};reclaim_rs_budgets();
  const auto entry_work=allowances.work_spent;
  if(local_domain_generation_==none||(local_domain_&&local_domain_generation_==none-1))
    return fail(err,errc::overflow,0,"workspace local domain generation exhausted");
  uint32_t unused{};if(!graph_slot(name,unused,err,false))return false;
  const auto* carrier=rs_fold_view(source,err);if(!carrier)return false;
  if(carrier->root()==none)return fail(err,errc::unsupported,0,"new experiment needs an owned fixed carrier");
  const auto* anchor=carrier->node(primary_cut);
  if(!anchor||!anchor->clade.count||anchor->clade.count>=carrier->observations().leaf_count())
    return fail(err,errc::invalid_graph,primary_cut,"new experiment needs a proper current primary");
  if((plan&&preorder_plan)||(plan_count&&!plan&&!preorder_plan))
    return fail(err,errc::invalid_graph,0,"local experiment needs one explicit PLAN representation");
  if(!rs_local_contributor_detail::is_fresh_experiment(policy.experiment))
    return fail(err,errc::unsupported,0,"workspace experiment requires a named fresh policy");
  const auto ceiling=rs_local_contributor_detail::experiment_cumulative_ceiling(policy.experiment);
  if(!allowances.work_limit||allowances.work_limit>ceiling||allowances.work_spent>allowances.work_limit||
     !allowances.persistence_limit||allowances.persistence_limit>ceiling||allowances.persistence_spent>allowances.persistence_limit)
    return fail(err,errc::invalid_graph,0,"workspace experiment needs explicit cumulative W/P allowances");
  clamp_kernel(policy.search.local.kernel,options_);
  if(policy.search.local.max_nodes>options_.max_search_nodes)policy.search.local.max_nodes=options_.max_search_nodes;
  if(policy.whole.max_leaves>options_.max_search_leaves)policy.whole.max_leaves=options_.max_search_leaves;
  rs_local_experiment_geometry geometry{};
  if(!rs_local_contributor_detail::policy_geometry(policy,geometry,err))return false;
  if(!scaffold_spec&&policy.experiment==rs_locus_experiment_kind::large&&
     (band.min_leaves<101||band.min_leaves>band.max_leaves||band.max_leaves>1300))
    return fail(err,errc::invalid_graph,0,"large experiment PLAN band must stay within101..1300");
  if(carrier->node_count()>policy.search.local.max_nodes||
     carrier->observations().class_count()>policy.search.local.kernel.max_classes||plan_count>carrier->node_count())
    return fail(err,errc::resource_limit,carrier->node_count(),"owned experiment carrier exceeds held source geometry");
  uint64_t extra{},reservation{};
  if(!role_reservation(options_,extra,err)||!checked_add(reserved_bytes(),extra,reservation))
    return err.code!=errc::none?false:fail(err,errc::overflow,0,"owned experiment overlap reservation overflows");
  report.reserved_bytes=reservation;if(!admission(extra,false,err))return false;
  rs_local_domain_owner* staged{};if(!allocate_rs_local_domain_owner(name,staged,err))return false;
  const auto owned=budgets(*staged);
  staged->source=source;staged->source_providers=buffer<rs_budget_holder*>{*owned.controller};
  report.attempted=true;
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{policy.search.local.kernel.cancellation,stop},workspace_stop{options_.cancellation,stop};
  policy.search.local.kernel.cancellation=cancellation.get_token();
  bool cancelled{};uint64_t prefix{};
  auto kernel=policy.search.local.kernel;
  kernel.work.max_work=minimum(kernel.work.max_work,allowances.work_limit-entry_work);
  kernel.work.max_work=minimum(kernel.work.max_work,rs_local_contributor_detail::experiment_work_ceiling);
  rs_context_detail::meter work{kernel,prefix,cancelled,err};
  const bool begun=[&]() noexcept {
    // This real immutable pin is independent of both the named wrapper and
    // the old mutable experiment. Its matching release is prepaid here.
    rs_fold pinned;
    if(!work.take(2)||!pinned.share_from(*carrier,err))return false;
    owned.controller->note_copy(sizeof(void*));
    const rs_fold* roots[]{&pinned};
    buffer<rs_local_contributor_detail::backing_record> backing{*owned.scratch,true};
    if(!rs_locus_trajectory_detail::access::observe_backings(roots,1,*owned.scratch,backing,kernel,prefix,cancelled,err))return false;
    report.experiment_source_backings=backing.size();
    if(!work.take()||!staged->source_providers.reserve(backing.size(),err))return false;
    bool main_provider{};
    for(const auto& row:backing){
      if(!work.take())return false;
      if(row.provider==memory_){
        if(!main_provider){main_provider=true;++report.experiment_source_providers;}
        continue;
      }
      bool seen{};
      for(auto* prior:staged->source_providers){
        if(!work.take())return false;
        if(&prior->budget==row.provider){seen=true;break;}
      }
      if(seen)continue;
      rs_budget_holder* provider{};
      for(auto* candidate=rs_budgets_;candidate;candidate=candidate->next){
        if(!work.take())return false;
        if(&candidate->budget==row.provider){provider=candidate;break;}
      }
      if(!provider)return fail(err,errc::invalid_graph,0,"owned experiment source has no stable workspace provider");
      if(provider->leases==none)return fail(err,errc::overflow,0,"owned experiment source provider lease overflows");
      // One acquisition and its eventual release; reserve already covers all
      // distinct providers, so no fallible operation follows acquisition.
      if(!work.take(2)||!staged->source_providers.push(provider,err))return false;
      ++provider->leases;++report.experiment_source_providers;
      owned.controller->note_copy(sizeof(provider));
    }
    report.source_preparation_work=prefix;
    buffer<rs_conditional_port_spec> mapped{*owned.scratch,true};const auto* selected=plan;
    if(preorder_plan){const auto before=prefix;
      const bool converted=map_experiment_preorder(pinned,preorder_plan,plan_count,*owned.scratch,mapped,work);
      report.experiment_plan_work=prefix-before;if(!converted)return false;selected=mapped.data();
    }
    // Reserve the constant publication control before native initialization.
    // No fallible allocation or validation follows the final report and
    // cancellation checks before the workspace swap below.
    if(!work.take(2))return false;
    allowances.work_spent=entry_work+prefix;
    report.domain.allowances=allowances;
    if(prefix==kernel.work.max_work)
      return fail(err,errc::resource_limit,prefix,"owned experiment exhausted its operation allowance before bootstrap");
    const load_options output{.memory=owned.primary,.storage=options_.storage,.workers=1,
      .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    rs_local_domain_metrics initialized{};
    bool converted{};
    if(scaffold_spec){
      auto remaining_policy=policy;auto limits=*scaffold_limits;
      const auto remaining=kernel.work.max_work-prefix;
      remaining_policy.search.local.kernel.work.max_work=remaining;
      clamp_kernel(limits.kernel,options_);
      if(limits.kernel.work.max_work>remaining)limits.kernel.work.max_work=remaining;
      if(rooted_spr){
        const rs_scaffold_spr_limits spr_limits{limits.kernel,limits.max_atoms,limits.max_neighborhoods,limits.max_candidates,limits.retain};
        converted=staged->value.initialize_scaffold_spr_experiment(pinned,*scaffold_spec,selected,plan_count,band,
          primary_cut,seed,remaining_policy,allowances,owned,output,spr_limits,*scaffold_report,err);
      }else converted=staged->value.initialize_scaffold_experiment(pinned,*scaffold_spec,selected,plan_count,band,
          primary_cut,seed,remaining_policy,allowances,owned,output,limits,*scaffold_report,err);
      initialized=scaffold_report->domain;
    }else converted=rs_local_domain_access::initialize_experiment(staged->value,pinned,selected,plan_count,band,
      primary_cut,nullptr,0,seed,policy,allowances,owned,output,initialized,err,entry_work,kernel.work.max_work);
    if(!initialized.allowances.work_limit&&initialized.work==0)initialized.allowances=allowances;
    report.domain=initialized;
    if(initialized.allowances.work_limit!=allowances.work_limit||
       initialized.allowances.persistence_limit!=allowances.persistence_limit||
       initialized.allowances.work_spent<allowances.work_spent||
       initialized.allowances.work_spent>allowances.work_limit||
       initialized.allowances.work_spent-entry_work>kernel.work.max_work||
       initialized.allowances.persistence_spent!=allowances.persistence_spent)
      return fail(err,errc::overflow,0,"owned experiment initialization changed cumulative allowances");
    allowances=initialized.allowances;cancelled|=initialized.cancelled;
    if(!converted)return false;
    if(cancellation.stop_requested()){
      cancelled=true;return fail(err,errc::resource_limit,0,"owned experiment cancelled before publication");
    }
    return true;
  }();
  // All invocation-local source/scratch pins have now retired. The staged
  // native carrier and its provider leases independently own the new lifetime.
  if(allowances.work_spent<entry_work+prefix)allowances.work_spent=entry_work+prefix;
  report.domain.allowances=allowances;report.domain.work=allowances.work_spent-entry_work;
  if(!report.source_preparation_work)report.source_preparation_work=prefix-report.experiment_plan_work;
  uint64_t copies{};
  memory_budget* roles[]{owned.controller,owned.domain,owned.observations,owned.context,owned.local_owner,
    owned.scratch,owned.primary,owned.alternate};
  for(auto* provider:roles)
    if(!add(copies,provider->tracked_copy_bytes(),err))break;
  report.experiment_copy_bytes=copies;report.cancelled=cancelled||cancellation.stop_requested();
  if(report.cancelled&&err.code==errc::none)
    fail(err,errc::resource_limit,0,"owned experiment cancelled before publication");
  const bool complete=begun&&err.code==errc::none&&!owned.scratch->current()&&!report.cancelled;
  if(begun&&owned.scratch->current())fail(err,errc::invalid_graph,0,"owned experiment scratch did not drain");
  if(!complete){
    staged->~rs_local_domain_owner();memory_->deallocate(staged);
    for(unsigned i=0;i<role_count;++i)report.budgets[i]=observe(*roles[i]);
    report.experiment_temporary[3]=observe(*owned.scratch);
    report.domain.controller_current_bytes=report.budgets[controller].current_bytes;
    report.domain.domain_current_bytes=report.budgets[domain].current_bytes;
    report.domain.outcome=rs_local_spr_outcome::unavailable;report.domain.stop_error=err;
    report.domain.cancelled=report.cancelled;report.domain.ready=report.domain.retained=report.domain.published=false;
    reclaim_rs_budgets();return false;
  }
  auto* previous=local_domain_;local_domain_=staged;
  if(previous){++local_domain_generation_;previous->~rs_local_domain_owner();memory_->deallocate(previous);
    report.experiment_replaced_owner=true;}
  result={local_domain_generation_,this};report.handle=result;report.published=report.domain.published=true;
  observe_roles(*staged,report);report.experiment_temporary[3]=observe(*owned.scratch);
  reclaim_rs_budgets();return true;
}
bool workspace::begin_rs_local_experiment_impl(const char* name,const char* pb_path,const rs_conditional_port_spec* plan,
    const detail::conditional_preorder_spec* preorder_plan,size_t plan_count,rs_chart_band band,uint64_t primary_cut,
    uint64_t seed,rs_locus_trajectory_limits policy,rs_local_domain_allowances allowances,rs_local_domain_handle& result,
    resident_rs_local_domain_report& report,error& err) noexcept {
  report={};result={};report.domain.allowances=allowances;timer elapsed{report.total_ns};reclaim_rs_budgets();
  const auto entry_work=allowances.work_spent,entry_persistence=allowances.persistence_spent;
  if(local_domain_)return fail(err,errc::invalid_graph,0,"a workspace local domain already exists");
  if(local_domain_generation_==none)return fail(err,errc::overflow,0,"workspace local domain generation exhausted");
  uint32_t unused{};if(!graph_slot(name,unused,err,false))return false;
  if(!pb_path||!*pb_path||!strcmp(pb_path,"-"))return fail(err,errc::malformed,0,"local experiment needs a nonempty native PB path");
  size_t path_size{};while(path_size<4096&&pb_path[path_size])++path_size;
  if(path_size==4096)return fail(err,errc::resource_limit,0,"local experiment PB path exceeds4095 bytes");
  if((plan&&preorder_plan)||(plan_count&&!plan&&!preorder_plan))
    return fail(err,errc::invalid_graph,0,"local experiment needs one explicit PLAN representation");
  if(!rs_local_contributor_detail::is_fresh_experiment(policy.experiment))
    return fail(err,errc::unsupported,0,"workspace experiment requires a named fresh policy");
  const auto cumulative_ceiling=rs_local_contributor_detail::experiment_cumulative_ceiling(policy.experiment);
  if(!allowances.work_limit||allowances.work_limit>cumulative_ceiling||allowances.work_spent>allowances.work_limit||
     !allowances.persistence_limit||allowances.persistence_limit>cumulative_ceiling||allowances.persistence_spent>allowances.persistence_limit)
    return fail(err,errc::invalid_graph,0,"workspace experiment needs explicit cumulative W/P allowances");
  clamp_kernel(policy.search.local.kernel,options_);
  if(policy.search.local.max_nodes>options_.max_search_nodes)policy.search.local.max_nodes=options_.max_search_nodes;
  if(policy.whole.max_leaves>options_.max_search_leaves)policy.whole.max_leaves=options_.max_search_leaves;
  rs_local_experiment_geometry geometry{};
  if(!rs_local_contributor_detail::policy_geometry(policy,geometry,err))return false;
  uint64_t extra{},transient{},reservation{};
  if(!role_reservation(options_,extra,err)||!persistence_reservation(options_,transient,err)||!add(extra,transient,err)||
     !checked_add(reserved_bytes(),extra,reservation))
    return err.code!=errc::none?false:fail(err,errc::overflow,0,"workspace experiment overlap reservation overflows");
  report.reserved_bytes=reservation;if(!admission(extra,false,err))return false;
  rs_local_domain_owner* staged{};if(!allocate_rs_local_domain_owner(name,staged,err))return false;
  report.attempted=true;
  memory_budget writer{native_detail::writer_budget_bytes},reload_graph{options_.working_bytes},
    reload_fold{options_.working_bytes},io{options_.score_bytes};
  const auto owned=budgets(*staged);
  const load_options output{.memory=owned.primary,.storage=options_.storage,.workers=1,
    .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{policy.search.local.kernel.cancellation,stop},workspace_stop{options_.cancellation,stop};
  policy.search.local.kernel.cancellation=cancellation.get_token();
  rs_context_limits persistence_limits{.work={minimum(options_.max_node_site_work,rs_local_contributor_detail::experiment_work_ceiling)},.max_classes=options_.max_active_sites,
    .tile_classes=options_.tile_sites,.cancellation=cancellation.get_token()};
  const auto persistence_available=allowances.persistence_limit-allowances.persistence_spent;
  if(persistence_limits.work.max_work>persistence_available)persistence_limits.work.max_work=persistence_available;
  uint64_t persistence_work{};bool cancelled{};
  rs_context_detail::meter persistence{persistence_limits,persistence_work,cancelled,err};
  const auto observe_prefix=[&]() noexcept {
    allowances.persistence_spent=entry_persistence+persistence_work;
    report.domain.allowances=allowances;report.experiment_persistence_work=persistence_work;
  };
  const auto take_p=[&](uint64_t amount=1) noexcept {
    const bool taken=persistence.take(amount);observe_prefix();return taken;
  };
  const auto absorb_p=[&](uint64_t amount) noexcept {
    if(persistence_work>persistence_limits.work.max_work||amount>persistence_limits.work.max_work-persistence_work)
      return fail(err,errc::overflow,persistence_work,"local experiment native preparation exceeded admitted P");
    persistence_work+=amount;observe_prefix();return true;
  };
  const auto p_remaining=[&]() noexcept {return persistence_limits.work.max_work-persistence_work;};
  const bool begun=[&]() noexcept {
    rs_fold carrier;
    {
      input_source input;
      if(!take_p())return false;
      report.experiment_input_opened=input.open(pb_path,options_.input,io,err);
      report.experiment_input=input.metrics();
      if(!report.experiment_input_opened||!take_p(0))return false;
      graph loaded{};auto graph_options=output;graph_options.memory=&reload_graph;
      graph_options.native_clade_cancellation=cancellation.get_token();
      if(!take_p())return false;
      report.native_clade_repair_limit=p_remaining();graph_options.max_native_clade_work=report.native_clade_repair_limit;
      report.experiment_loaded=load_native(input.view(),graph_options,loaded,err);
      report.native_clade_repair_work=loaded.metrics.native_clade_repair_work;
      if(!report.experiment_loaded||!take_p(0)||!take_p())return false;
      report.experiment_finalized=finalize_graph(loaded,graph_options,err);
      if(!report.experiment_finalized||!take_p(0)||!take_p())return false;
      auto observation_options=output;observation_options.memory=owned.observations;
      const bool prepared=carrier.initialize_checkpoint(loaded,observation_options,rs_normalization::explicit_binary,
        {p_remaining()},report.experiment_preparation,err);
      if(!absorb_p(report.experiment_preparation.work)||!prepared||!take_p(0))return false;
    }
    // Native graph/file owners have drained; only this call's source wrapper
    // and the new OBSERVATIONS backing remain until conversion transfers pins.
    if(carrier.node_count()>policy.search.local.max_nodes)
      return fail(err,errc::resource_limit,carrier.node_count(),"local experiment carrier exceeds held source-node policy");
    if(carrier.observations().class_count()>policy.search.local.kernel.max_classes)
      return fail(err,errc::resource_limit,carrier.observations().class_count(),"local experiment observations exceed held class policy");
    if(plan_count>carrier.node_count())return fail(err,errc::invalid_graph,plan_count,"local experiment PLAN exceeds current carrier geometry");
    if(!take_p())return false;
    const bool scored=carrier.score({p_remaining()},report.experiment_verification,err,owned.scratch);
    if(!absorb_p(report.experiment_verification.work)||!scored||!take_p(0))return false;
    buffer<rs_conditional_port_spec> mapped{*owned.scratch,true};const auto* selected=plan;
    if(preorder_plan){
      auto limits=policy.search.local.kernel;const auto remaining=allowances.work_limit-allowances.work_spent;
      if(limits.work.max_work>remaining)limits.work.max_work=remaining;
      uint64_t mapping_work{};bool mapping_cancelled{};
      rs_context_detail::meter mapping{limits,mapping_work,mapping_cancelled,err};
      const bool mapped_plan=map_experiment_preorder(carrier,preorder_plan,plan_count,*owned.scratch,mapped,mapping);
      cancelled|=mapping_cancelled;report.experiment_plan_work=mapping_work;
      if(mapping_work>remaining)return fail(err,errc::overflow,mapping_work,"local experiment PLAN mapping exceeded W");
      allowances.work_spent+=mapping_work;observe_prefix();
      if(!mapped_plan)return false;
      selected=mapped.data();
    }
    const auto before_native=allowances;rs_local_domain_metrics initialized{};
    const bool converted=staged->value.initialize_experiment(carrier,selected,plan_count,band,primary_cut,nullptr,0,
      seed,policy,allowances,owned,output,initialized,err);
    // Empty native entry-guard failures have no additional debit. Admitted
    // failures carry the initializer's complete actual bootstrap prefix.
    if(!initialized.allowances.work_limit)initialized.allowances=before_native;
    report.domain=initialized;
    if(initialized.allowances.work_limit!=before_native.work_limit||initialized.allowances.persistence_limit!=before_native.persistence_limit||
       initialized.allowances.work_spent<before_native.work_spent||initialized.allowances.work_spent>before_native.work_limit||
       initialized.allowances.persistence_spent!=before_native.persistence_spent)
      return fail(err,errc::invalid_graph,0,"local experiment initializer returned inconsistent allowances");
    allowances=initialized.allowances;cancelled|=initialized.cancelled;
    if(!converted||!take_p(0))return false;
    return true;
  }();
  // All borrowed file/graph/source/PLAN wrappers have retired at this boundary.
  observe_prefix();report.domain.work=allowances.work_spent-entry_work;observe_roles(*staged,report);
  memory_budget* temporary[]{&writer,&reload_graph,&reload_fold,owned.scratch,&io};
  for(unsigned i=0;i<5;++i)report.experiment_temporary[i]=observe(*temporary[i]);
  bool drained=true;
  for(unsigned i=0;i<5;++i)if(temporary[i]->current()){
    drained=false;
    if(err.code==errc::none)fail(err,errc::invalid_graph,i,"local experiment temporary provider did not drain");
  }
  uint64_t copies{};bool copies_ok=true;
  for(const auto* provider:staged->providers)if(provider&&!add(copies,provider->budget.tracked_copy_bytes(),err)){
    copies_ok=false;break;
  }
  if(copies_ok)copies_ok=add(copies,writer.tracked_copy_bytes(),err)&&add(copies,reload_graph.tracked_copy_bytes(),err)&&
    add(copies,reload_fold.tracked_copy_bytes(),err)&&add(copies,io.tracked_copy_bytes(),err);
  report.experiment_copy_bytes=copies;report.cancelled=cancelled||cancellation.stop_requested();
  if(!begun||!copies_ok||!drained||report.cancelled){
    if(begun&&copies_ok&&drained&&report.cancelled&&err.code==errc::none)
      fail(err,errc::resource_limit,report.domain.allowances.work_spent,"workspace experiment cancelled before publication");
    staged->~rs_local_domain_owner();memory_->deallocate(staged);
    memory_budget* retained_roles[]{owned.controller,owned.domain,owned.observations,owned.context,
      owned.local_owner,owned.scratch,owned.primary,owned.alternate};
    for(unsigned i=0;i<8;++i)report.budgets[i]=observe(*retained_roles[i]);
    for(unsigned i=0;i<5;++i)report.experiment_temporary[i]=observe(*temporary[i]);
    reclaim_rs_budgets();
    report.domain.domain_current_bytes=report.budgets[domain].current_bytes;
    report.domain.controller_current_bytes=report.budgets[controller].current_bytes;
    report.domain.outcome=rs_local_spr_outcome::unavailable;report.domain.stop_error=err;
    report.domain.cancelled=report.cancelled;
    report.domain.ready=report.domain.retained=report.domain.published=false;return false;
  }
  local_domain_=staged;result={local_domain_generation_,this};report.handle=result;
  report.reserved_bytes=reservation;report.published=report.domain.published=true;return true;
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
bool workspace::enrich_rs_local_domain(rs_local_domain_handle handle,object_handle source,uint64_t revision,uint64_t port,
    rs_local_enrichment_limits limits,resident_rs_local_enrichment_report& report,error& err,ogi::stop_token caller) noexcept {
  report={};err={};timer elapsed{report.common.total_ns};
  if(!valid_rs_local_domain(handle,err)||!describe_rs_local_domain(report.common,err))return false;
  rs_local_query_basis basis{};if(!local_domain_->value.query_basis(basis,err))return false;
  if(basis.revision!=revision){report.enrichment.stale=true;
    return fail(err,errc::invalid_graph,revision,"workspace enrichment expected revision is stale");}
  const auto* graph=graph_view(source,err);if(!graph||!admission(0,false,err))return false;
  report.common.reserved_bytes=reserved_bytes();clamp_kernel(limits.kernel,options_);
  limits.ordinary.tile_sites=minimum(limits.ordinary.tile_sites,options_.tile_sites);
  limits.ordinary.max_active_sites=minimum(limits.ordinary.max_active_sites,options_.max_active_sites);
  limits.ordinary.max_node_site_work=minimum(limits.ordinary.max_node_site_work,options_.max_node_site_work);
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept{(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{caller,stop},request_stop{limits.kernel.cancellation,stop},workspace_stop{options_.cancellation,stop};
  limits.kernel.cancellation=cancellation.get_token();
  const bool result=local_domain_->value.enrich_ordinary_part(basis,*graph,port,limits,report.enrichment,err,cancellation.get_token());
  error observed{};const bool inspected=local_domain_->value.inspect(report.common.domain,observed);
  if(!inspected&&err.code==errc::none)err=observed;
  report.enrichment.domain=report.common.domain;observe_roles(*local_domain_,report.common);
  report.common.attempted=report.enrichment.attempted;report.common.published=report.enrichment.published;
  report.common.cancelled=report.enrichment.cancelled;return result&&inspected;
}
bool workspace::inspect_rs_local_enrichment(rs_local_domain_handle handle,rs_local_enrichment_summary& report,error& err) const noexcept {
  return valid_rs_local_domain(handle,err)&&local_domain_->value.inspect_enrichment(report,err);
}
bool workspace::begin_rs_local_enrichment(rs_local_domain_handle handle,object_handle source,uint64_t revision,
    rs_local_enrichment_limits limits,resident_rs_local_enrichment_report& report,error& err,ogi::stop_token caller) noexcept {
  report={};err={};timer elapsed{report.common.total_ns};
  if(!valid_rs_local_domain(handle,err)||!describe_rs_local_domain(report.common,err))return false;
  rs_local_query_basis basis{};if(!local_domain_->value.query_basis(basis,err))return false;
  if(basis.revision!=revision){report.enrichment.stale=true;
    return fail(err,errc::invalid_graph,revision,"workspace enrichment expected revision is stale");}
  const auto* graph=graph_view(source,err);if(!graph||!admission(0,false,err))return false;
  report.common.reserved_bytes=reserved_bytes();clamp_kernel(limits.kernel,options_);
  limits.ordinary.tile_sites=minimum(limits.ordinary.tile_sites,options_.tile_sites);
  limits.ordinary.max_active_sites=minimum(limits.ordinary.max_active_sites,options_.max_active_sites);
  limits.ordinary.max_node_site_work=minimum(limits.ordinary.max_node_site_work,options_.max_node_site_work);
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept{(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{caller,stop},request_stop{limits.kernel.cancellation,stop},workspace_stop{options_.cancellation,stop};
  limits.kernel.cancellation=cancellation.get_token();
  const bool result=local_domain_->value.begin_ordinary_enrichment(basis,*graph,limits,report.enrichment,err,cancellation.get_token());
  error observed{};const bool inspected=local_domain_->value.inspect(report.common.domain,observed);
  if(!inspected&&err.code==errc::none)err=observed;
  report.enrichment.domain=report.common.domain;observe_roles(*local_domain_,report.common);
  report.common.attempted=report.enrichment.attempted;report.common.published=report.enrichment.published;
  report.common.cancelled=report.enrichment.cancelled;return result&&inspected;
}
bool workspace::enrich_prepared_rs_local_domain(rs_local_domain_handle handle,uint64_t revision,uint64_t port,
    rs_local_enrichment_limits limits,resident_rs_local_enrichment_report& report,error& err,ogi::stop_token caller) noexcept {
  report={};err={};timer elapsed{report.common.total_ns};
  if(!valid_rs_local_domain(handle,err)||!describe_rs_local_domain(report.common,err))return false;
  rs_local_query_basis basis{};if(!local_domain_->value.query_basis(basis,err))return false;
  if(basis.revision!=revision){report.enrichment.stale=true;
    return fail(err,errc::invalid_graph,revision,"workspace enrichment expected revision is stale");}
  if(!admission(0,false,err))return false;
  report.common.reserved_bytes=reserved_bytes();clamp_kernel(limits.kernel,options_);
  limits.ordinary.tile_sites=minimum(limits.ordinary.tile_sites,options_.tile_sites);
  limits.ordinary.max_active_sites=minimum(limits.ordinary.max_active_sites,options_.max_active_sites);
  limits.ordinary.max_node_site_work=minimum(limits.ordinary.max_node_site_work,options_.max_node_site_work);
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept{(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{caller,stop},request_stop{limits.kernel.cancellation,stop},workspace_stop{options_.cancellation,stop};
  limits.kernel.cancellation=cancellation.get_token();
  const bool result=local_domain_->value.enrich_prepared_part(basis,port,limits,report.enrichment,err,cancellation.get_token());
  error observed{};const bool inspected=local_domain_->value.inspect(report.common.domain,observed);
  if(!inspected&&err.code==errc::none)err=observed;
  report.enrichment.domain=report.common.domain;observe_roles(*local_domain_,report.common);
  report.common.attempted=report.enrichment.attempted;report.common.published=report.enrichment.published;
  report.common.cancelled=report.enrichment.cancelled;return result&&inspected;
}
bool workspace::end_rs_local_enrichment(rs_local_domain_handle handle,uint64_t revision,
    resident_rs_local_enrichment_report& report,error& err) noexcept {
  report={};err={};timer elapsed{report.common.total_ns};
  if(!valid_rs_local_domain(handle,err)||!describe_rs_local_domain(report.common,err))return false;
  rs_local_query_basis basis{};if(!local_domain_->value.query_basis(basis,err))return false;
  if(basis.revision!=revision){report.enrichment.stale=true;
    return fail(err,errc::invalid_graph,revision,"workspace enrichment expected revision is stale");}
  const bool result=local_domain_->value.discard_ordinary_enrichment(report.enrichment,err);
  error observed{};const bool inspected=local_domain_->value.inspect(report.common.domain,observed);
  if(!inspected&&err.code==errc::none)err=observed;
  report.enrichment.domain=report.common.domain;observe_roles(*local_domain_,report.common);
  report.common.attempted=report.enrichment.attempted;report.common.published=report.enrichment.published;
  report.common.cancelled=report.enrichment.cancelled;return result&&inspected;
}
rs_scaffold_outcome workspace::sweep_rs_local_domain(rs_local_domain_handle handle,uint64_t revision,
    rs_local_rich_sweep_limits limits,resident_rs_local_rich_sweep_report& report,error& err,ogi::stop_token caller) noexcept {
  report={};err={};timer elapsed{report.common.total_ns};
  report.pool_per_port=limits.pool_per_port;report.max_sweeps=limits.max_sweeps;report.max_candidates=limits.max_candidates;
  if(!valid_rs_local_domain(handle,err)||!describe_rs_local_domain(report.common,err))return rs_scaffold_outcome::unavailable;
  rs_local_query_basis basis{};if(!local_domain_->value.query_basis(basis,err))return rs_scaffold_outcome::unavailable;
  if(basis.revision!=revision){report.sweep.stale=true;
    fail(err,errc::invalid_graph,revision,"workspace one-away sweep expected revision is stale");return rs_scaffold_outcome::unavailable;}
  if(!admission(0,false,err))return rs_scaffold_outcome::unavailable;
  report.common.reserved_bytes=reserved_bytes();clamp_kernel(limits.kernel,options_);
  report.max_work=limits.kernel.work.max_work;report.max_classes=limits.kernel.max_classes;report.tile_classes=limits.kernel.tile_classes;
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept{(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{caller,stop},request_stop{limits.kernel.cancellation,stop},workspace_stop{options_.cancellation,stop};
  limits.kernel.cancellation=cancellation.get_token();
  auto outcome=local_domain_->value.sweep_one_away(basis,limits,report.sweep,err,cancellation.get_token());
  error observed{};const bool inspected=local_domain_->value.inspect(report.common.domain,observed);
  if(!inspected){if(err.code==errc::none)err=observed;outcome=rs_scaffold_outcome::unavailable;}
  report.sweep.domain=report.common.domain;observe_roles(*local_domain_,report.common);
  report.common.attempted=report.sweep.attempted;report.common.published=report.sweep.adopted;
  report.common.cancelled=report.sweep.cancelled;return outcome;
}
rs_scaffold_outcome workspace::optimize_rs_local_domain_parts(rs_local_domain_handle handle,uint64_t revision,
    rs_local_part_round_limits limits,resident_rs_local_part_round_report& report,error& err,ogi::stop_token caller) noexcept {
  report={};err={};timer elapsed{report.common.total_ns};
  report.max_parts=limits.max_parts;report.starts=limits.starts;report.perturbation_depth=limits.perturbation_depth;
  report.max_quanta=limits.max_quanta;report.spr_cuts=limits.spr_cuts;report.pool_per_port=limits.pool_per_port;
  report.max_neighborhoods=limits.part.max_neighborhoods;report.max_spr_escapes=limits.part.max_spr_escapes;
  report.retain=limits.part.retain;report.closure_sweeps=limits.sweep.max_sweeps;report.closure_candidates=limits.sweep.max_candidates;
  if(!valid_rs_local_domain(handle,err)||!describe_rs_local_domain(report.common,err))return rs_scaffold_outcome::unavailable;
  rs_local_query_basis basis{};if(!local_domain_->value.query_basis(basis,err))return rs_scaffold_outcome::unavailable;
  if(basis.revision!=revision){report.round.stale=true;
    fail(err,errc::invalid_graph,revision,"workspace part optimization expected revision is stale");return rs_scaffold_outcome::unavailable;}
  if(!admission(0,false,err))return rs_scaffold_outcome::unavailable;
  report.common.reserved_bytes=reserved_bytes();clamp_kernel(limits.kernel,options_);
  report.max_work=limits.kernel.work.max_work;report.max_classes=limits.kernel.max_classes;report.tile_classes=limits.kernel.tile_classes;
  error observed{};report.before_trials_available=local_domain_->value.inspect_trials(report.before_trials,observed);
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept{(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{caller,stop},request_stop{limits.kernel.cancellation,stop},workspace_stop{options_.cancellation,stop};
  limits.kernel.cancellation=cancellation.get_token();
  auto outcome=local_domain_->value.optimize_parts(basis,limits,report.round,err,cancellation.get_token());
  observed={};report.after_trials_available=local_domain_->value.inspect_trials(report.after_trials,observed);
  observed={};const bool inspected=local_domain_->value.inspect(report.common.domain,observed);
  if(!inspected){if(err.code==errc::none)err=observed;outcome=rs_scaffold_outcome::unavailable;}
  report.round.domain=report.common.domain;observe_roles(*local_domain_,report.common);
  report.common.attempted=report.round.attempted;
  report.common.published=report.round.parts_published!=0||report.round.closure.adopted;
  report.common.cancelled=report.round.cancelled;return outcome;
}
bool workspace::diagnose_rs_local_domain_parts(rs_local_domain_handle handle,uint64_t revision,
    rs_context_limits limits,resident_rs_local_split_report& report,error& err,ogi::stop_token caller) noexcept {
  report={};err={};timer elapsed{report.common.total_ns};
  if(!valid_rs_local_domain(handle,err)||!describe_rs_local_domain(report.common,err))return false;
  rs_local_query_basis basis{};if(!local_domain_->value.query_basis(basis,err))return false;
  if(basis.revision!=revision){report.split.stale=true;
    return fail(err,errc::invalid_graph,revision,"workspace part diagnostic expected revision is stale");}
  if(!admission(0,false,err))return false;
  report.common.reserved_bytes=reserved_bytes();clamp_kernel(limits,options_);
  report.max_work=limits.work.max_work;report.max_classes=limits.max_classes;report.tile_classes=limits.tile_classes;
  error observed{};report.before_trials_available=local_domain_->value.inspect_trials(report.before_trials,observed);
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept{(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{caller,stop},request_stop{limits.cancellation,stop},workspace_stop{options_.cancellation,stop};
  limits.cancellation=cancellation.get_token();
  const bool result=local_domain_->value.diagnose_parts(basis,limits,report.split,err,cancellation.get_token());
  observed={};report.after_trials_available=local_domain_->value.inspect_trials(report.after_trials,observed);
  observed={};const bool inspected=local_domain_->value.inspect(report.common.domain,observed);
  if(!inspected&&err.code==errc::none)err=observed;
  report.split.domain=report.common.domain;observe_roles(*local_domain_,report.common);
  report.common.attempted=report.split.attempted;report.common.published=false;
  report.common.cancelled=report.split.cancelled;return result&&inspected;
}
bool workspace::induced_rs_local_domain(rs_local_domain_handle handle,uint64_t revision,
    const char* csv,size_t csv_size,rs_induced_limits limits,resident_rs_local_induced_report& report,
    error& err,ogi::stop_token caller,const rs_local_induced_observer* observer) noexcept {
  report={};err={};timer elapsed{report.common.total_ns};report.expected_revision=revision;
  if(!valid_rs_local_domain(handle,err)||!describe_rs_local_domain(report.common,err))return false;
  report.induced.domain=report.common.domain;
  rs_local_query_basis basis{};if(!local_domain_->value.query_basis(basis,err))return false;
  if(basis.revision!=revision){report.induced.stale=true;
    return fail(err,errc::invalid_graph,revision,"workspace induced response expected revision is stale");}
  // The native restriction and rows borrow the existing empty CONTEXT and
  // LOCAL_OWNER reservations; no new provider or retained registry is added.
  if(!admission(0,false,err))return false;
  report.common.reserved_bytes=reserved_bytes();clamp_kernel(limits.kernel,options_);
  report.max_work=limits.kernel.work.max_work;report.max_classes=limits.kernel.max_classes;
  report.tile_classes=limits.kernel.tile_classes;report.max_nodes=limits.max_nodes;report.max_edges=limits.max_edges;
  error observed{};report.before_trials_available=local_domain_->value.inspect_trials(report.before_trials,observed);
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept{(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{caller,stop},request_stop{limits.kernel.cancellation,stop},
    workspace_stop{options_.cancellation,stop};
  limits.kernel.cancellation=cancellation.get_token();
  const bool result=local_domain_->value.induced_response_csv(basis,csv,csv_size,limits,report.induced,err,
    cancellation.get_token(),observer);
  observed={};report.after_trials_available=local_domain_->value.inspect_trials(report.after_trials,observed);
  observed={};const bool inspected=local_domain_->value.inspect(report.common.domain,observed);
  if(!inspected){
    if(err.code==errc::none)err=observed;
    report.induced.completed=report.induced.lower_bound_available=report.induced.response.completed=false;
    report.induced.response.inside_relaxation=report.induced.response.reference_relaxation=0;
    report.induced.status=rs_status::invalid;
  }
  report.induced.domain=report.common.domain;observe_roles(*local_domain_,report.common);
  report.common.attempted=report.induced.attempted;report.common.published=false;
  report.common.cancelled=report.induced.cancelled;return result&&inspected;
}
bool workspace::optimize_induced_rs_local_domain(rs_local_domain_handle handle,uint64_t revision,uint64_t port,
    rs_local_induced_optimize_limits limits,resident_rs_local_induced_optimize_report& report,
    error& err,ogi::stop_token caller) noexcept {
  report={};err={};timer elapsed{report.common.total_ns};report.expected_revision=revision;report.port=port;
  report.max_nodes=limits.max_nodes;report.max_edges=limits.max_edges;
  report.max_prefixes=limits.max_prefixes;report.max_objectives=limits.max_objectives;
  if(!valid_rs_local_domain(handle,err)||!describe_rs_local_domain(report.common,err))return false;
  report.domain_inspected=true;
  report.optimization.domain=report.common.domain;
  rs_local_query_basis basis{};if(!local_domain_->value.query_basis(basis,err))return false;
  if(basis.revision!=revision){report.optimization.stale=true;
    return fail(err,errc::invalid_graph,revision,"workspace induced optimization expected revision is stale");}
  if(!admission(0,false,err))return false;
  report.common.reserved_bytes=reserved_bytes();clamp_kernel(limits.kernel,options_);
  report.max_work=limits.kernel.work.max_work;report.max_classes=limits.kernel.max_classes;report.tile_classes=limits.kernel.tile_classes;
  error observed{};report.before_trials_available=local_domain_->value.inspect_trials(report.before_trials,observed);
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept{(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{caller,stop},request_stop{limits.kernel.cancellation,stop},workspace_stop{options_.cancellation,stop};
  limits.kernel.cancellation=cancellation.get_token();
  const bool result=local_domain_->value.optimize_induced_part(basis,port,limits,report.optimization,err,cancellation.get_token());
  observed={};report.after_trials_available=local_domain_->value.inspect_trials(report.after_trials,observed);
  observed={};const bool inspected=local_domain_->value.inspect(report.common.domain,observed);
  report.domain_inspected=inspected;
  if(!inspected&&err.code==errc::none)err=observed;
  report.optimization.domain=report.common.domain;observe_roles(*local_domain_,report.common);
  report.common.attempted=report.optimization.attempted;report.common.published=report.optimization.published;
  report.common.cancelled=report.optimization.cancelled;return result&&inspected;
}
bool workspace::begin_rs_local_session(rs_local_domain_handle handle,uint64_t revision,
    rs_local_session_limits limits,resident_rs_local_session_report& report,error& err,ogi::stop_token caller) noexcept {
  report=resident_rs_local_session_report{};err={};timer elapsed{report.common.total_ns};report.expected_revision=revision;
  if(!valid_rs_local_domain(handle,err)||!describe_rs_local_domain(report.common,err))return false;
  rs_local_query_basis basis{};if(!local_domain_->value.query_basis(basis,err))return false;
  if(basis.revision!=revision){error observed{};(void)local_domain_->value.inspect_session(report.session,observed);
    return fail(err,errc::invalid_graph,revision,"workspace RS session expected revision is stale");}
  if(!admission(0,false,err))return false;
  report.common.reserved_bytes=reserved_bytes();clamp_kernel(limits.kernel,options_);
  clamp_kernel(limits.rich.kernel,options_);
  clamp_kernel(limits.repartition.rich_child.kernel,options_);
  limits.ordinary.ordinary.tile_sites=minimum(limits.ordinary.ordinary.tile_sites,options_.tile_sites);
  limits.ordinary.ordinary.max_active_sites=minimum(limits.ordinary.ordinary.max_active_sites,options_.max_active_sites);
  limits.ordinary.ordinary.max_node_site_work=minimum(limits.ordinary.ordinary.max_node_site_work,options_.max_node_site_work);
  const auto before=report.common.domain.revision;
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept{(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{caller,stop},request_stop{limits.kernel.cancellation,stop},workspace_stop{options_.cancellation,stop};
  // Native begin links request tokens for this call, then strips cancellation
  // borrows from its durable policy. Never store this local token in limits.
  report.begun=local_domain_->value.begin_session(basis,limits,report.session,err,cancellation.get_token());
  error observed{};const bool inspected=local_domain_->value.inspect(report.common.domain,observed);
  if(!inspected&&err.code==errc::none)err=observed;
  report.session.domain=report.common.domain;observe_roles(*local_domain_,report.common);
  report.common.attempted=report.session.attempted;report.common.cancelled=report.session.cancelled;
  report.common.published=report.common.domain.revision!=before;
  return report.begun&&inspected;
}
rs_scaffold_outcome workspace::advance_rs_local_session(rs_local_domain_handle handle,uint64_t max_steps,
    resident_rs_local_session_report& report,error& err,ogi::stop_token caller) noexcept {
  report=resident_rs_local_session_report{};err={};timer elapsed{report.common.total_ns};report.max_steps=max_steps;
  if(!valid_rs_local_domain(handle,err)||!describe_rs_local_domain(report.common,err))return rs_scaffold_outcome::unavailable;
  if(max_steps&&!admission(0,false,err))return rs_scaffold_outcome::unavailable;
  report.common.reserved_bytes=reserved_bytes();const auto before=report.common.domain.revision;
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept{(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{caller,stop},workspace_stop{options_.cancellation,stop};
  report.advanced=true;
  report.outcome=local_domain_->value.advance_session(max_steps,report.session,err,cancellation.get_token());
  error observed{};const bool inspected=local_domain_->value.inspect(report.common.domain,observed);
  if(!inspected){if(err.code==errc::none)err=observed;report.outcome=rs_scaffold_outcome::unavailable;}
  report.session.domain=report.common.domain;observe_roles(*local_domain_,report.common);
  report.common.attempted=max_steps&&report.session.attempted;report.common.cancelled=report.session.cancelled;
  report.common.published=report.common.domain.revision!=before;return report.outcome;
}
bool workspace::inspect_rs_local_session(rs_local_domain_handle handle,resident_rs_local_session_report& report,error& err) const noexcept {
  report=resident_rs_local_session_report{};err={};timer elapsed{report.common.total_ns};
  if(!valid_rs_local_domain(handle,err)||!describe_rs_local_domain(report.common,err))return false;
  const bool result=local_domain_->value.inspect_session(report.session,err);
  report.session.domain=report.common.domain;observe_roles(*local_domain_,report.common);
  report.common.cancelled=report.session.cancelled;return result;
}
bool workspace::discard_rs_local_session(rs_local_domain_handle handle,resident_rs_local_session_report& report,error& err) noexcept {
  report=resident_rs_local_session_report{};err={};timer elapsed{report.common.total_ns};
  if(!valid_rs_local_domain(handle,err)||!describe_rs_local_domain(report.common,err))return false;
  // Cleanup acquires no new role and remains possible under resource pressure.
  report.discarded=local_domain_->value.discard_session(report.session,err);
  error observed{};const bool inspected=local_domain_->value.inspect(report.common.domain,observed);
  if(!inspected&&err.code==errc::none)err=observed;
  report.session.domain=report.common.domain;observe_roles(*local_domain_,report.common);
  report.common.attempted=report.session.attempted;report.common.cancelled=report.session.cancelled;
  return report.discarded&&inspected;
}
bool workspace::continue_rs_local_domain(rs_local_domain_handle handle,uint64_t revision,uint64_t expected_query,
    uint64_t expected_joint,uint64_t expected_old_ceiling,uint64_t new_joint_ceiling,uint64_t operation_work,
    resident_rs_local_continuation_report& report,error& err) noexcept {
  report={};timer elapsed{report.common.total_ns};
  if(!valid_rs_local_domain(handle,err)||!describe_rs_local_domain(report.common,err))return false;
  rs_local_query_basis basis{};if(!local_domain_->value.query_basis(basis,err))return false;
  if(basis.revision!=revision){
    if(!local_domain_->value.inspect_continuation(report.continuation,err))return false;
    report.continuation.stale=true;
    return fail(err,errc::invalid_graph,revision,"workspace continuation expected revision is stale");
  }
  if(!admission(0,false,err))return false;
  report.common.reserved_bytes=reserved_bytes();
  operation_work=minimum(operation_work,options_.max_node_site_work);
  const bool result=local_domain_->value.admit_prepared_continuation(basis,expected_query,expected_joint,
    expected_old_ceiling,new_joint_ceiling,operation_work,report.continuation,err);
  error observed{};const bool current=local_domain_->value.inspect(report.common.domain,observed);
  if(!current&&err.code==errc::none)err=observed;
  report.continuation.domain=report.common.domain;observe_roles(*local_domain_,report.common);
  report.common.attempted=report.continuation.attempted;report.common.published=report.continuation.published;
  return result&&current;
}
bool workspace::inspect_rs_local_continuation(rs_local_domain_handle handle,
    resident_rs_local_continuation_report& report,error& err) const noexcept {
  report={};timer elapsed{report.common.total_ns};
  if(!valid_rs_local_domain(handle,err)||!describe_rs_local_domain(report.common,err))return false;
  report.common.reserved_bytes=reserved_bytes();
  const bool result=local_domain_->value.inspect_continuation(report.continuation,err);
  error observed{};const bool current=local_domain_->value.inspect(report.common.domain,observed);
  if(!current&&err.code==errc::none)err=observed;
  report.continuation.domain=report.common.domain;observe_roles(*local_domain_,report.common);
  return result&&current;
}
rs_local_refinement_outcome workspace::refine_rs_local_domain(rs_local_domain_handle handle,uint64_t expected_revision,
    uint64_t root,rs_local_refinement_seed seed,rs_local_refinement_limits limits,
    resident_rs_local_refinement_report& report,error& err,ogi::stop_token caller) noexcept {
  report={};timer elapsed{report.common.total_ns};
  if(!valid_rs_local_domain(handle,err)||!describe_rs_local_domain(report.common,err))return rs_local_refinement_outcome::unavailable;
  rs_local_query_basis basis{};if(!local_domain_->value.query_basis(basis,err))return rs_local_refinement_outcome::unavailable;
  if(basis.revision!=expected_revision){report.refinement.stale=true;
    fail(err,errc::invalid_graph,expected_revision,"workspace refinement expected revision is stale");return rs_local_refinement_outcome::unavailable;}
  if(!admission(0,false,err))return rs_local_refinement_outcome::unavailable;
  const auto reservation=reserved_bytes();clamp_kernel(limits.kernel,options_);
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept{(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{caller,stop},request_stop{limits.kernel.cancellation,stop},workspace_stop{options_.cancellation,stop};
  limits.kernel.cancellation=cancellation.get_token();
  auto result=local_domain_->value.refine_part(basis,root,seed,limits,report.refinement,err,cancellation.get_token());
  error observed{};if(!local_domain_->value.inspect(report.common.domain,observed)){
    if(err.code==errc::none)err=observed;
    result=rs_local_refinement_outcome::unavailable;}
  report.refinement.domain=report.common.domain;observe_roles(*local_domain_,report.common);
  report.common.attempted=report.refinement.attempted;report.common.published=report.refinement.published;
  report.common.cancelled=report.refinement.cancelled;report.common.reserved_bytes=reservation;return result;
}
bool workspace::inspect_rs_local_refinement(rs_local_domain_handle handle,rs_local_refinement_summary& report,error& err) const noexcept {
  report={};return valid_rs_local_domain(handle,err)&&local_domain_->value.inspect_refinement(report,err);
}
bool workspace::begin_rs_local_prepared_refinement(rs_local_domain_handle handle,uint64_t revision,uint64_t root,
    const rs_local_prepared_start* starts,size_t count,rs_local_prepared_limits limits,
    resident_rs_local_prepared_report& report,error& err,ogi::stop_token caller) noexcept {
  report={};timer elapsed{report.common.total_ns};
  if(!valid_rs_local_domain(handle,err)||!describe_rs_local_domain(report.common,err))return false;
  rs_local_query_basis basis{};
  if(!prepared_basis(local_domain_->value,revision,report.prepared,basis,err)||!admission(0,false,err))return false;
  report.common.reserved_bytes=reserved_bytes();clamp_kernel(limits.kernel,options_);
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept{(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{caller,stop},request_stop{limits.kernel.cancellation,stop},workspace_stop{options_.cancellation,stop};
  limits.kernel.cancellation=cancellation.get_token();
  const bool result=local_domain_->value.begin_prepared_refinement(basis,root,starts,count,limits,
    report.prepared,err,cancellation.get_token());
  const bool observed=observe_prepared(*local_domain_,report,err);return result&&observed;
}
rs_local_refinement_outcome workspace::advance_rs_local_prepared_refinement(rs_local_domain_handle handle,
    uint64_t revision,uint64_t neighborhoods,rs_context_limits limits,resident_rs_local_prepared_report& report,
    error& err,ogi::stop_token caller) noexcept {
  return advance_rs_local_prepared_refinement(handle,revision,rs_local_prepared_quantum{neighborhoods,0},limits,report,err,caller);
}
rs_local_refinement_outcome workspace::advance_rs_local_prepared_refinement(rs_local_domain_handle handle,
    uint64_t revision,rs_local_prepared_quantum quantum,rs_context_limits limits,resident_rs_local_prepared_report& report,
    error& err,ogi::stop_token caller) noexcept {
  report={};timer elapsed{report.common.total_ns};
  if(!valid_rs_local_domain(handle,err)||!describe_rs_local_domain(report.common,err))return rs_local_refinement_outcome::unavailable;
  rs_local_query_basis basis{};
  if(!prepared_basis(local_domain_->value,revision,report.prepared,basis,err)||!admission(0,false,err))return rs_local_refinement_outcome::unavailable;
  report.common.reserved_bytes=reserved_bytes();clamp_kernel(limits,options_);
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept{(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{caller,stop},request_stop{limits.cancellation,stop},workspace_stop{options_.cancellation,stop};
  limits.cancellation=cancellation.get_token();
  const auto result=local_domain_->value.advance_prepared_refinement(basis,quantum,limits,
    report.prepared,err,cancellation.get_token());
  return observe_prepared(*local_domain_,report,err)?result:rs_local_refinement_outcome::unavailable;
}
rs_local_refinement_outcome workspace::publish_rs_local_prepared_refinement(rs_local_domain_handle handle,
    uint64_t revision,rs_context_limits limits,resident_rs_local_prepared_report& report,error& err,
    ogi::stop_token caller) noexcept {
  report={};timer elapsed{report.common.total_ns};
  if(!valid_rs_local_domain(handle,err)||!describe_rs_local_domain(report.common,err))return rs_local_refinement_outcome::unavailable;
  rs_local_query_basis basis{};
  if(!prepared_basis(local_domain_->value,revision,report.prepared,basis,err)||!admission(0,false,err))return rs_local_refinement_outcome::unavailable;
  report.common.reserved_bytes=reserved_bytes();clamp_kernel(limits,options_);
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept{(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{caller,stop},request_stop{limits.cancellation,stop},workspace_stop{options_.cancellation,stop};
  limits.cancellation=cancellation.get_token();
  const auto result=local_domain_->value.publish_prepared_refinement(basis,limits,report.prepared,err,cancellation.get_token());
  return observe_prepared(*local_domain_,report,err)?result:rs_local_refinement_outcome::unavailable;
}
bool workspace::discard_rs_local_prepared_refinement(rs_local_domain_handle handle,resident_rs_local_prepared_report& report,
    error& err) noexcept {
  report={};timer elapsed{report.common.total_ns};
  if(!valid_rs_local_domain(handle,err)||!describe_rs_local_domain(report.common,err))return false;
  report.common.reserved_bytes=reserved_bytes();
  const bool result=local_domain_->value.discard_prepared_refinement(report.prepared,err);
  const bool observed=observe_prepared(*local_domain_,report,err);return result&&observed;
}
bool workspace::inspect_rs_local_prepared_refinement(rs_local_domain_handle handle,resident_rs_local_prepared_report& report,
    error& err) const noexcept {
  report={};timer elapsed{report.common.total_ns};
  if(!valid_rs_local_domain(handle,err)||!describe_rs_local_domain(report.common,err))return false;
  report.common.reserved_bytes=reserved_bytes();
  const bool result=local_domain_->value.inspect_prepared_refinement(report.prepared,err);
  const bool observed=observe_prepared(*local_domain_,report,err);return result&&observed;
}
bool workspace::fork_rs_local_domain(const char* name,const char* path,rs_local_fork_request request,
    rs_chart_persistence_limits limits,uint64_t& extra_persistence_work,rs_local_domain_handle& result,
    resident_rs_local_fork_report& out,error& err) noexcept {
  out={};result={};auto& report=out.common;timer elapsed{report.common.total_ns};reclaim_rs_budgets();
  if(local_domain_)return fail(err,errc::invalid_graph,0,"a workspace local domain already exists");
  if(local_domain_generation_==none)return fail(err,errc::overflow,0,"workspace local domain generation exhausted");
  uint32_t unused{};if(!graph_slot(name,unused,err,false))return false;
  uint64_t extra{},transient{},reservation{};
  if(!role_reservation(options_,extra,err)||!persistence_reservation(options_,transient,err)||!add(extra,transient,err)||
     !checked_add(reserved_bytes(),extra,reservation))
    return err.code!=errc::none?false:fail(err,errc::overflow,0,"workspace local fork overlap reservation overflows");
  report.common.reserved_bytes=reservation;if(!admission(extra,false,err))return false;
  clamp_persistence(limits,options_);rs_local_domain_owner* staged{};
  if(!allocate_rs_local_domain_owner(name,staged,err))return false;
  memory_budget writer{native_detail::writer_budget_bytes},reload_graph{options_.working_bytes},reload_fold{options_.working_bytes},io{options_.score_bytes};
  auto& query=staged->providers[scratch]->budget;persistence_observation observed{report,{&writer,&reload_graph,&reload_fold,&query,&io}};
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept{(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,stop},workspace_stop{options_.cancellation,stop};limits.cancellation=cancellation.get_token();
  const auto owned=budgets(*staged);const load_options output{.memory=owned.primary,.storage=options_.storage,.workers=1,
    .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
  report.common.attempted=true;
  const bool forked=staged->value.fork_checkpoint(path,request,owned,output,{&writer,&reload_graph,&reload_fold,&query},io,
    limits,extra_persistence_work,out.fork,err);
  report.persistence=out.fork.persistence;report.extra_persistence_work=extra_persistence_work;observe_roles(*staged,report.common);
  if(!forked){report.temporary[3]=observe(query);observed.providers[3]=nullptr;
    staged->~rs_local_domain_owner();memory_->deallocate(staged);reclaim_rs_budgets();
    for(auto& budget:report.common.budgets)budget.current_bytes=0;
    report.temporary[3].current_bytes=0;
    report.common.cancelled=report.persistence.cancelled;return false;}
  local_domain_=staged;result={local_domain_generation_,this};report.common.handle=result;
  report.common.domain=report.persistence.domain;report.common.reserved_bytes=reservation;report.common.published=true;
  report.common.cancelled=report.persistence.cancelled;return true;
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
    if(const auto* original=local_domain_->construction.carrier_view()){
      if(!work.take()||!roots.push(original,err))return false;
      query.note_copy(sizeof(rs_fold*));
    }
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
