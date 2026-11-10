#include <ogi_phylo/larch3_workspace.hpp>
#include "larch3_rs_conditional_internal.hpp"
#include "rs_context_internal.hpp"
#include <ogi/new.hpp>
#include <string.h>

namespace ogi_phylo::larch3 {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
bool conditional_name(const char* name) noexcept {
  if(!name||!*name)return false;
  const auto letter=[](unsigned char c) noexcept {return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='_';};
  if(!letter(static_cast<unsigned char>(*name)))return false;
  for(size_t i=0;name[i];++i)
    if(i>=63||(!letter(static_cast<unsigned char>(name[i]))&&!(name[i]>='0'&&name[i]<='9')))return false;
  return true;
}
bool conditional_path(const char* path,error& err) noexcept {
  return (path&&*path&&strcmp(path,"-"))||fail(err,errc::invalid_graph,0,"conditional chart persistence needs a plain file path");
}
resident_sample_budget observed_budget(const memory_budget& budget) noexcept {
  return {budget.limit(),budget.current(),budget.peak(),budget.scratch_peak(),budget.allocation_count(),budget.tracked_copy_bytes()};
}
struct conditional_timer {
  uint64_t& output;uint64_t begin{clock_ns()};
  ~conditional_timer(){output=clock_ns()-begin;}
};
struct conditional_budget_capture {
  const memory_budget& budget;resident_sample_budget& output;
  ~conditional_budget_capture(){output=observed_budget(budget);}
};
void clamp_kernel(rs_context_limits& limits,const workspace_options& options,const rs_context_limits* ceiling=nullptr) noexcept {
  if(limits.work.max_work>options.max_node_site_work)limits.work.max_work=options.max_node_site_work;
  if(limits.max_classes>options.max_active_sites)limits.max_classes=options.max_active_sites;
  if(limits.tile_classes>options.tile_sites)limits.tile_classes=options.tile_sites;
  if(ceiling) {
    if(limits.work.max_work>ceiling->work.max_work)limits.work=ceiling->work;
    if(limits.max_classes>ceiling->max_classes)limits.max_classes=ceiling->max_classes;
    if(limits.tile_classes>ceiling->tile_classes)limits.tile_classes=ceiling->tile_classes;
  }
}
void clamp_family(rs_part_family_limits& limits,const workspace_options& options,const rs_part_family_limits* ceiling=nullptr) noexcept {
  clamp_kernel(limits.kernel,options,ceiling?&ceiling->kernel:nullptr);
  if(ceiling) {
    if(limits.max_sources>ceiling->max_sources)limits.max_sources=ceiling->max_sources;
    if(limits.max_options>ceiling->max_options)limits.max_options=ceiling->max_options;
    if(limits.max_derivations>ceiling->max_derivations)limits.max_derivations=ceiling->max_derivations;
  }
}
void clamp_persistence(rs_chart_persistence_limits& limits,const workspace_options& options) noexcept {
  if(limits.work.max_work>options.max_node_site_work)limits.work.max_work=options.max_node_site_work;
  if(limits.max_bytes>options.input.max_input_bytes)limits.max_bytes=options.input.max_input_bytes;
}
rs_part_family_limits workspace_ceiling(const workspace_options& options) noexcept {
  // Policy ceilings differ from the default per-operation request. Keep the
  // held source/option/derivation limits and use current numerical policy.
  rs_part_family_limits ceiling{};
  ceiling.kernel.work.max_work=options.max_node_site_work;
  ceiling.kernel.max_classes=options.max_active_sites;
  ceiling.kernel.tile_classes=options.tile_sites;
  return ceiling;
}
bool within_ceiling(const rs_part_family_limits& value,const rs_part_family_limits& ceiling) noexcept {
  return value.kernel.work.max_work<=ceiling.kernel.work.max_work&&value.kernel.max_classes<=ceiling.kernel.max_classes&&
    value.kernel.tile_classes<=ceiling.kernel.tile_classes&&value.max_sources<=ceiling.max_sources&&
    value.max_options<=ceiling.max_options&&value.max_derivations<=ceiling.max_derivations;
}
bool valid_family(const rs_part_family_limits& limits,size_t donors,error& err) noexcept {
  return (limits.max_sources&&limits.max_sources<=64&&donors<=limits.max_sources&&limits.max_options&&limits.max_options<=64&&
      limits.max_derivations&&limits.max_derivations<=100000&&limits.kernel.tile_classes&&limits.kernel.max_classes)||
    fail(err,errc::invalid_graph,0,"invalid conditional chart construction limits");
}
bool conditional_roster(const workspace& owner,rs_part_bank_handle bank,size_t count,
    const char* unsupported,error& err) noexcept {
  if(count>=2)return true;
  // A partitioned family starts with its exact carrier language and may gain
  // its first real donor through whole-locus enrichment. No fabricated donor
  // or extra logical source is needed to construct that initial grammar.
  if(count==1){
    rs_part_bank_stats current{};
    if(!owner.inspect_rs_part_bank(bank,current,err))return false;
    if(current.mode==rs_part_bank_mode::partitioned)return true;
  }
  return fail(err,errc::unsupported,0,unsupported);
}
struct plan_meter {
  uint64_t limit{},work{};bool cancelled{};ogi::stop_token cancellation{};error& err;
  uint64_t copied{},growth_copied{};
  bool take() noexcept {
    if(cancellation.stop_requested()) {
      cancelled=true;return fail(err,errc::resource_limit,work,"conditional chart PLAN mapping cancelled");
    }
    if(work==limit)return fail(err,errc::resource_limit,work,"conditional chart PLAN mapping work cap reached");
    ++work;return true;
  }
  bool copy_room(uint64_t amount,uint64_t growth=0) noexcept {
    return (growth<=none-copied&&amount<=none-copied-growth&&growth<=none-growth_copied)||
      fail(err,errc::overflow,0,"conditional chart PLAN copy accounting overflows");
  }
  void note_copy(memory_budget& query,uint64_t amount,uint64_t growth=0) noexcept {
    copied+=amount+growth;growth_copied+=growth;query.note_copy(amount);
  }
};
bool map_preorder_plan(const rs_fold& carrier,const detail::conditional_preorder_spec* input,size_t count,
    memory_budget& query,buffer<rs_conditional_port_spec>& mapped,plan_meter& work) noexcept {
  if(!count)return true;
  if(!input||!work.take())return false;
  if(carrier.node_count()>__SIZE_MAX__/sizeof(uint64_t)||count>__SIZE_MAX__/sizeof(rs_conditional_port_spec))
    return fail(work.err,errc::resource_limit,count,"conditional chart PLAN mapping exceeds address space");
  buffer<uint64_t> preorder{query,true},pending{query,true};
  const auto push_pending=[&](uint64_t id) noexcept {
    const auto growth=pending.size()==pending.capacity()?uint64_t(pending.size())*sizeof(uint64_t):0;
    if(!work.copy_room(sizeof(uint64_t),growth)||!pending.push(id,work.err))return false;
    work.note_copy(query,sizeof(uint64_t),growth);return true;
  };
  if(!preorder.reserve(size_t(carrier.node_count()),work.err)||!push_pending(carrier.root()))return false;
  while(!pending.empty()) {
    if(!work.take())return false;
    const auto id=pending[pending.size()-1];pending.pop();const auto* node=carrier.node(id);
    if(!node||preorder.size()>=carrier.node_count())return fail(work.err,errc::invalid_graph,id,"conditional chart PLAN carrier walk is invalid");
    if(!work.copy_room(sizeof(uint64_t))||!preorder.push(id,work.err))return false;
    work.note_copy(query,sizeof(uint64_t));
    if(node->logical_leaf==__UINT64_MAX__) {
      if(!work.take())return false;
      if(node->partition_count!=1)return fail(work.err,errc::unsupported,id,"conditional chart PLAN needs fixed binary forms");
      const auto* partition=carrier.partition(node->partitions_begin);
      if(!partition||partition->slot_count!=2)return fail(work.err,errc::unsupported,id,"conditional chart PLAN needs binary partitions");
      uint64_t children[2]{};
      for(unsigned side=0;side<2;++side) {
        if(!work.take())return false;
        const auto* slot=carrier.slot(partition->slots_begin+side);
        if(!slot||slot->alternative_count!=1)return fail(work.err,errc::unsupported,id,"conditional chart PLAN source has choices");
        children[side]=carrier.alternative(slot->alternatives_begin);
        if(children[side]>=id||!carrier.node(children[side]))return fail(work.err,errc::invalid_graph,id,"conditional chart PLAN child order is invalid");
      }
      if(!push_pending(children[1])||!push_pending(children[0]))return false;
    }
  }
  if(!mapped.resize(count,work.err))return false;
  for(size_t i=0;i<count;++i) {
    if(!work.take())return false;
    if(input[i].preorder>=preorder.size()||uint64_t(input[i].role)>1)
      return fail(work.err,errc::invalid_graph,input[i].preorder,"conditional chart PLAN preorder or role is invalid");
    if(!work.copy_room(sizeof(rs_conditional_port_spec)))return false;
    mapped[i]={preorder[size_t(input[i].preorder)],input[i].role};work.note_copy(query,sizeof(rs_conditional_port_spec));
  }
  return true;
}
bool absorb_mapping(rs_chart_builder_update_metrics& report,const plan_meter& mapping,error& err) noexcept {
  uint64_t work{},selection{},copied{},growth{};
  if(!checked_add(report.work,mapping.work,work)||!checked_add(report.selection_work,mapping.work,selection)||
     !checked_add(report.copied_bytes,mapping.copied,copied)||!checked_add(report.growth_copied_bytes,mapping.growth_copied,growth))
    return fail(err,errc::overflow,0,"conditional chart PLAN construction work overflows");
  report.work=work;report.selection_work=selection;report.copied_bytes=copied;report.growth_copied_bytes=growth;
  report.cancelled=report.cancelled||mapping.cancelled;report.attempted=true;return true;
}
bool absorb_mapping(rs_conditional_chart_persistence_metrics& report,const plan_meter& mapping,error& err) noexcept {
  uint64_t work{},structure{},copied{};
  if(!checked_add(report.work,mapping.work,work)||!checked_add(report.structure_work,mapping.work,structure)||
     !checked_add(report.copy_bytes,mapping.copied,copied))
    return fail(err,errc::overflow,0,"conditional chart PLAN persistence work overflows");
  report.work=work;report.structure_work=structure;report.copy_bytes=copied;
  report.cancelled=report.cancelled||mapping.cancelled;report.attempted=true;return true;
}
}

struct workspace::rs_conditional_chart_session_owner {
  char name[64]{};rs_part_bank_handle bank{};
  rs_budget_holder* primary{};rs_budget_holder* alternate{};
  rs_chart_session_limits limits{};rs_chart_band band{};
  uint64_t projection_work{},projection_copy_bytes{},shared_domain_bytes{};
  memory_budget domain,query;
  rs_conditional_chart_session value;
  rs_conditional_chart_session_owner(uint64_t domain_bytes,uint64_t query_bytes) noexcept:domain{domain_bytes},query{query_bytes}{}
};

const char* workspace::rs_conditional_chart_builder_name() const noexcept {
  return conditional_chart_builder_?conditional_chart_builder_->name:nullptr;
}
const char* workspace::rs_conditional_chart_session_name() const noexcept {
  return conditional_chart_session_?conditional_chart_session_->name:nullptr;
}
bool workspace::valid_rs_conditional_chart_builder(rs_conditional_chart_builder_handle handle,error& err) const noexcept {
  return (handle.owner==this&&conditional_chart_builder_&&!chart_builder_&&handle.generation==chart_builder_generation_)||
    fail(err,errc::invalid_graph,0,"invalid, foreign, stale or wrong-mode conditional chart builder handle");
}
bool workspace::valid_rs_conditional_chart_session(rs_conditional_chart_session_handle handle,error& err) const noexcept {
  return (handle.owner==this&&conditional_chart_session_&&!chart_session_&&handle.generation==chart_session_generation_)||
    fail(err,errc::invalid_graph,0,"invalid, foreign, stale or wrong-mode conditional chart session handle");
}
void workspace::clear_rs_conditional_chart_builder() noexcept {
  if(conditional_chart_builder_) {
    auto* owner=conditional_chart_builder_;conditional_chart_builder_=nullptr;
    owner->~rs_conditional_chart_builder_owner();memory_->deallocate(owner);
  }
  if(chart_builder_generation_!=__UINT64_MAX__)++chart_builder_generation_;
  reclaim_rs_budgets();
}
void workspace::clear_rs_conditional_chart_session() noexcept {
  if(conditional_chart_session_) {
    auto* owner=conditional_chart_session_;conditional_chart_session_=nullptr;
    owner->~rs_conditional_chart_session_owner();memory_->deallocate(owner);
  }
  if(chart_session_generation_!=__UINT64_MAX__)++chart_session_generation_;
  reclaim_rs_budgets();
}
uint64_t workspace::rs_conditional_chart_session_reserved_bytes() const noexcept {
  uint64_t result{};return !conditional_chart_session_?0:
    checked_add(conditional_chart_session_->domain.limit(),conditional_chart_session_->query.limit(),result)?result:__UINT64_MAX__;
}
uint64_t workspace::rs_conditional_chart_session_owned_bytes() const noexcept {
  uint64_t result{};return !conditional_chart_session_?0:
    checked_add(conditional_chart_session_->domain.current(),conditional_chart_session_->query.current(),result)?result:__UINT64_MAX__;
}
uint64_t workspace::rs_conditional_chart_session_peak_bytes() const noexcept {
  uint64_t result{};return !conditional_chart_session_?0:
    checked_add(conditional_chart_session_->domain.peak(),conditional_chart_session_->query.peak(),result)?result:__UINT64_MAX__;
}
bool workspace::rs_conditional_chart_session_uses_budget(const memory_budget* budget) const noexcept {
  return conditional_chart_session_&&(budget==&conditional_chart_session_->primary->budget||budget==&conditional_chart_session_->alternate->budget);
}
bool workspace::collect_rs_local_conditional_roots(buffer<const rs_fold*>& roots,memory_budget& query,
    rs_context_limits limits,uint64_t& work,bool& cancelled,error& err) const noexcept {
  rs_context_detail::meter meter{limits,work,cancelled,err};
  const auto append=[&](const rs_conditional_chart_detail::builder_view& view) noexcept {
    for(size_t i=0;i<view.source_count;++i){
      if(!meter.take()||!view.ordered[i]||!roots.push(view.ordered[i],err))
        return err.code!=errc::none?false:fail(err,errc::invalid_graph,i,"conditional retirement root is absent");
      query.note_copy(sizeof(rs_fold*));
    }
    return true;
  };
  using access=rs_conditional_chart_detail::configuration_access;
  if(conditional_chart_builder_){rs_conditional_chart_detail::builder_view view{};
    if(!access::view(conditional_chart_builder_->value,view,err)||!append(view))return false;}
  if(conditional_chart_session_){rs_conditional_chart_detail::session_view view{};
    if(!access::view(conditional_chart_session_->value,view,err)||!append(view.builder))return false;
    if(view.witness){
      if(!meter.take()||!roots.push(view.witness,err))return false;
      query.note_copy(sizeof(rs_fold*));
    }
  }
  return meter.take(0);
}
bool workspace::lookup_rs_conditional_chart_builder(const char* name,rs_conditional_chart_builder_handle& output,error& err) const noexcept {
  if(!conditional_name(name))return fail(err,errc::malformed,0,"invalid conditional chart builder name");
  if(!conditional_chart_builder_||chart_builder_||strcmp(conditional_chart_builder_->name,name))
    return fail(err,errc::invalid_graph,0,"unknown conditional chart builder");
  output={chart_builder_generation_,this};return true;
}
bool workspace::lookup_rs_conditional_chart_session(const char* name,rs_conditional_chart_session_handle& output,error& err) const noexcept {
  if(!conditional_name(name))return fail(err,errc::malformed,0,"invalid conditional chart session name");
  if(!conditional_chart_session_||chart_session_||strcmp(conditional_chart_session_->name,name))
    return fail(err,errc::invalid_graph,0,"unknown conditional chart session");
  output={chart_session_generation_,this};return true;
}
bool workspace::drop_rs_conditional_chart_builder(rs_conditional_chart_builder_handle handle,error& err) noexcept {
  if(!valid_rs_conditional_chart_builder(handle,err))return false;
  clear_rs_conditional_chart_builder();return true;
}
bool workspace::drop_rs_conditional_chart_session(rs_conditional_chart_session_handle handle,error& err) noexcept {
  if(!valid_rs_conditional_chart_session(handle,err))return false;
  clear_rs_conditional_chart_session();return true;
}
bool workspace::inspect_rs_conditional_chart_builder(rs_conditional_chart_builder_handle handle,
    rs_conditional_chart_metrics& report,error& err) const noexcept {
  return valid_rs_conditional_chart_builder(handle,err)&&conditional_chart_builder_->value.inspect(report,err);
}
bool workspace::inspect_rs_conditional_chart_builder_port(rs_conditional_chart_builder_handle handle,uint64_t ordinal,
    rs_conditional_port_metrics& report,error& err) const noexcept {
  return valid_rs_conditional_chart_builder(handle,err)&&conditional_chart_builder_->value.inspect_port(ordinal,report,err);
}
bool workspace::describe_rs_conditional_chart_session(resident_rs_conditional_session_report& report,error& err) const noexcept {
  if(!conditional_chart_session_||chart_session_)return fail(err,errc::invalid_graph,0,"conditional chart session is unavailable");
  const auto& owner=*conditional_chart_session_;resident_rs_conditional_session_report observed{};
  if(!owner.value.inspect(observed.progress,err))return false;
  observed.session={chart_session_generation_,this};observed.bank=owner.bank;observed.version=observed.progress.version;
  observed.primary=observed_budget(owner.primary->budget);observed.alternate=observed_budget(owner.alternate->budget);
  observed.domain=observed_budget(owner.domain);observed.query=observed_budget(owner.query);
  observed.projection_work=owner.projection_work;observed.projection_copy_bytes=owner.projection_copy_bytes;
  observed.shared_domain_bytes=owner.shared_domain_bytes;observed.reserved_bytes=reserved_bytes();report=observed;return true;
}
bool workspace::inspect_rs_conditional_chart_session(rs_conditional_chart_session_handle handle,
    resident_rs_conditional_session_report& report,error& err) const noexcept {
  return valid_rs_conditional_chart_session(handle,err)&&describe_rs_conditional_chart_session(report,err);
}
bool workspace::inspect_rs_conditional_chart_assignment(rs_conditional_chart_session_handle handle,
    rs_conditional_assignment_set set,uint64_t port,rs_conditional_chart_assignment& report,error& err) const noexcept {
  return valid_rs_conditional_chart_session(handle,err)&&conditional_chart_session_->value.inspect_assignment(set,port,report,err);
}

bool workspace::begin_rs_conditional_chart_builder(const char* name,rs_part_bank_handle bank,
    const rs_conditional_port_spec* plan,size_t plan_count,rs_chart_band band,rs_part_family_limits limits,
    rs_conditional_chart_builder_handle& output,resident_rs_conditional_builder_report& report,error& err) noexcept {
  return begin_rs_conditional_chart_builder_impl(name,bank,plan,nullptr,plan_count,band,limits,output,report,err);
}
bool workspace::begin_rs_conditional_chart_builder_impl(const char* name,rs_part_bank_handle bank,
    const rs_conditional_port_spec* plan,const detail::conditional_preorder_spec* preorder,size_t plan_count,
    rs_chart_band band,rs_part_family_limits limits,rs_conditional_chart_builder_handle& output,
    resident_rs_conditional_builder_report& report,error& err) noexcept {
  if(chart_builder_||conditional_chart_builder_)return fail(err,errc::invalid_graph,0,"an RS chart builder already exists; drop it before begin");
  if(chart_builder_generation_==__UINT64_MAX__)return fail(err,errc::resource_limit,0,"RS chart builder generation exhausted");
  uint32_t unused{};if(!graph_slot(name,unused,err,false))return false;
  const rs_fold* sources[65]{};size_t count{};
  if(!copy_rs_chart_builder_sources(bank,sources,65,count,err))return false;
  if(!conditional_roster(*this,bank,count,"conditional chart builder needs a carrier and at least one donor",err))return false;
  if((plan_count&&((plan!=nullptr)==(preorder!=nullptr)))||plan_count>sources[0]->node_count()||!band.min_leaves||band.min_leaves>band.max_leaves)
    return fail(err,errc::invalid_graph,0,"invalid conditional chart marked plan or band");
  if(!options_.controller_bytes||!options_.score_bytes)
    return fail(err,errc::resource_limit,0,"conditional chart builder needs positive domain and query limits");
  uint64_t extra{};
  if(!checked_add(options_.controller_bytes,options_.score_bytes,extra))return fail(err,errc::overflow,0,"conditional chart builder reservation overflows");
  if(!admission(extra,false,err))return false;
  clamp_family(limits,options_);
  if(!clamp_rs_chart_builder_source_limits(bank,limits,err)||!valid_family(limits,count-1,err))return false;
  report={};report.bank=bank;report.attempted=true;conditional_timer timer{report.total_ns};
  memory_budget query{options_.score_bytes};conditional_budget_capture capture{query,report.query};
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.kernel.cancellation,stop},workspace_stop{options_.cancellation,stop};
  limits.kernel.cancellation=cancellation.get_token();const auto original_limits=limits;
  buffer<rs_conditional_port_spec> mapped{query,true};plan_meter mapping{limits.kernel.work.max_work,0,false,limits.kernel.cancellation,err};
  if(preorder&&!map_preorder_plan(*sources[0],preorder,plan_count,query,mapped,mapping)) {
    (void)absorb_mapping(report.update.update,mapping,err);return false;
  }
  if(preorder&&!absorb_mapping(report.update.update,mapping,err))return false;
  const auto* selected=preorder?mapped.data():plan;
  limits.kernel.work.max_work-=mapping.work;
  auto* storage=memory_->allocate(sizeof(rs_budget_holder),err);if(!storage)return false;
  auto* backing=::new(storage) rs_budget_holder{options_.controller_bytes,rs_budgets_};rs_budgets_=backing;
  auto* allocation=memory_->allocate(sizeof(rs_conditional_chart_builder_owner),err);
  if(!allocation){reclaim_rs_budgets();return false;}
  auto* owner=::new(allocation) rs_conditional_chart_builder_owner{};
  owner->bank=bank;owner->domain=backing;owner->band=band;owner->limits=original_limits;
  owner->limits.kernel.cancellation={};memcpy(owner->name,name,strlen(name)+1);
  rs_conditional_chart_update_metrics native_update{};
  bool begun=owner->value.initialize(*sources[0],sources+1,count-1,selected,plan_count,band,backing->budget,query,limits,native_update,err);
  report.update=native_update;
  mapped=buffer<rs_conditional_port_spec>{query,true};
  if(preorder&&!absorb_mapping(report.update.update,mapping,err))begun=false;
  if(begun&&preorder)begun=rs_conditional_chart_detail::configuration_access::restore_ceiling(owner->value,owner->limits,err);
  if(begun&&cancellation.stop_requested()) {
    begun=false;report.update.update.cancelled=true;fail(err,errc::resource_limit,report.update.update.work,"conditional chart begin cancelled before workspace publication");
  }
  report.domain=observed_budget(backing->budget);report.query=observed_budget(query);
  if(!begun) {
    owner->~rs_conditional_chart_builder_owner();memory_->deallocate(owner);reclaim_rs_budgets();
    report.domain.current_bytes=0;return false;
  }
  conditional_chart_builder_=owner;output={chart_builder_generation_,this};report.builder=output;
  report.reserved_bytes=reserved_bytes();report.published=true;return true;
}
bool workspace::add_rs_conditional_chart_builder(rs_conditional_chart_builder_handle handle,rs_fold_handle source,
    rs_context_limits limits,resident_rs_conditional_builder_report& report,error& err) noexcept {
  if(!valid_rs_conditional_chart_builder(handle,err))return false;
  const auto* donor=rs_fold_view(source,err);if(!donor)return false;
  if(!options_.score_bytes)return fail(err,errc::resource_limit,0,"conditional chart append needs a positive query limit");
  if(!admission(options_.score_bytes,false,err))return false;
  clamp_kernel(limits,options_,&conditional_chart_builder_->limits.kernel);
  if(!limits.tile_classes)return fail(err,errc::invalid_graph,0,"conditional chart append needs a positive tile");
  report={};report.builder=handle;report.source=source;report.bank=conditional_chart_builder_->bank;report.attempted=true;
  conditional_timer timer{report.total_ns};memory_budget query{options_.score_bytes};
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,stop},workspace_stop{options_.cancellation,stop};limits.cancellation=cancellation.get_token();
  const bool added=conditional_chart_builder_->value.add(*donor,query,limits,report.update,err);
  report.domain=observed_budget(conditional_chart_builder_->domain->budget);report.query=observed_budget(query);
  report.reserved_bytes=reserved_bytes();report.published=added&&report.update.update.changed;return added;
}
bool workspace::begin_rs_conditional_chart_search(const char* name,rs_conditional_chart_builder_handle handle,
    rs_chart_session_limits limits,rs_conditional_chart_session_handle& output,
    resident_rs_conditional_session_report& report,error& err) noexcept {
  if(!valid_rs_conditional_chart_builder(handle,err))return false;
  if(spr_session_||descent_session_||chart_session_||conditional_chart_session_)
    return fail(err,errc::invalid_graph,0,"an RS controller already exists; drop it before begin");
  if(chart_session_generation_==__UINT64_MAX__)return fail(err,errc::resource_limit,0,"RS chart session generation exhausted");
  uint32_t unused{};if(!graph_slot(name,unused,err,false))return false;
  if(!options_.controller_bytes||!options_.score_bytes||!options_.output_bytes)
    return fail(err,errc::resource_limit,0,"conditional chart search needs positive private budgets");
  uint64_t outputs{},extra{};
  if(!checked_mul(options_.output_bytes,2,outputs)||!checked_add(outputs,options_.controller_bytes,extra)||
     !checked_add(extra,options_.score_bytes,extra))return fail(err,errc::overflow,0,"conditional chart search reservation overflows");
  if(!admission(extra,false,err))return false;
  clamp_family(limits.family,options_,&conditional_chart_builder_->limits);
  if(!valid_family(limits.family,0,err))return false;
  if(!limits.family.kernel.max_classes)return fail(err,errc::invalid_graph,0,"conditional chart search needs a positive class cap");
  report={};report.bank=conditional_chart_builder_->bank;report.attempted=true;conditional_timer timer{report.total_ns};reclaim_rs_budgets();
  auto* first=memory_->allocate(sizeof(rs_budget_holder),err);if(!first)return false;
  auto* primary=::new(first) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=primary;
  auto* second=memory_->allocate(sizeof(rs_budget_holder),err);if(!second){reclaim_rs_budgets();return false;}
  auto* alternate=::new(second) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=alternate;
  auto* allocation=memory_->allocate(sizeof(rs_conditional_chart_session_owner),err);if(!allocation){reclaim_rs_budgets();return false;}
  auto* owner=::new(allocation) rs_conditional_chart_session_owner{options_.controller_bytes,options_.score_bytes};
  owner->bank=conditional_chart_builder_->bank;owner->primary=primary;owner->alternate=alternate;
  owner->limits=limits;owner->limits.family.kernel.cancellation={};owner->band=conditional_chart_builder_->band;
  memcpy(owner->name,name,strlen(name)+1);
  const load_options primary_options{.memory=&primary->budget,.storage=options_.storage,.workers=1,
    .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.family.kernel.cancellation,stop},workspace_stop{options_.cancellation,stop};
  limits.family.kernel.cancellation=cancellation.get_token();rs_conditional_chart_search_metrics binding{};
  bool begun=conditional_chart_builder_->value.begin_search(owner->value,primary_options,alternate->budget,
    owner->domain,owner->query,limits,binding,err);
  report.progress=binding.session;report.version=binding.version;report.projection_work=binding.projection_work;
  report.projection_copy_bytes=binding.projection_copy_bytes;report.shared_domain_bytes=binding.shared_domain_bytes;
  report.primary=observed_budget(primary->budget);report.alternate=observed_budget(alternate->budget);
  report.domain=observed_budget(owner->domain);report.query=observed_budget(owner->query);
  uint64_t reservation{};
  const bool reserved=checked_add(reserved_bytes(),owner->domain.limit(),reservation)&&checked_add(reservation,owner->query.limit(),reservation);
  if(begun&&cancellation.stop_requested()) {
    begun=false;report.progress.search.cancelled=true;
    fail(err,errc::resource_limit,report.progress.work,"conditional chart search cancelled before workspace publication");
  }
  if(!begun||!reserved) {
    if(!reserved)fail(err,errc::overflow,0,"conditional chart search live reservation overflows");
    owner->~rs_conditional_chart_session_owner();memory_->deallocate(owner);reclaim_rs_budgets();
    report.primary.current_bytes=report.alternate.current_bytes=report.domain.current_bytes=report.query.current_bytes=0;return false;
  }
  owner->projection_work=binding.projection_work;owner->projection_copy_bytes=binding.projection_copy_bytes;owner->shared_domain_bytes=binding.shared_domain_bytes;
  conditional_chart_session_=owner;output={chart_session_generation_,this};report.session=output;
  report.reserved_bytes=reservation;report.published=true;return true;
}
bool workspace::advance_rs_conditional_chart_session(rs_conditional_chart_session_handle handle,uint64_t quota,
    resident_rs_conditional_session_report& report,error& err) noexcept {
  if(!valid_rs_conditional_chart_session(handle,err))return false;
  rs_conditional_chart_session_metrics before{};if(!conditional_chart_session_->value.inspect(before,err))return false;
  if(quota&&before.phase!=rs_chart_session_phase::paused&&before.phase!=rs_chart_session_phase::complete)
    return fail(err,errc::invalid_graph,0,"conditional chart session is terminal, not resumable");
  resident_rs_conditional_session_report observed{};const auto begin=clock_ns();
  const bool advanced=conditional_chart_session_->value.advance(quota,observed.progress,err,options_.cancellation);
  const auto cause=err;const auto progress=observed.progress;error ignored{};
  if(describe_rs_conditional_chart_session(observed,ignored)){observed.progress=progress;observed.attempted=quota!=0;}
  observed.total_ns=clock_ns()-begin;report=observed;err=cause;return advanced;
}
bool workspace::advance_rs_conditional_chart_session_parallel(rs_conditional_chart_session_handle handle,uint64_t quota,
    uint32_t workers,resident_rs_conditional_parallel_report& report,error& err) noexcept {
  if(!valid_rs_conditional_chart_session(handle,err))return false;
  if(!workers||workers>64)return fail(err,errc::malformed,0,"conditional chart workers must be in 1..64");
  rs_conditional_chart_session_metrics before{};if(!conditional_chart_session_->value.inspect(before,err))return false;
  if(quota&&before.phase!=rs_chart_session_phase::paused&&before.phase!=rs_chart_session_phase::complete)
    return fail(err,errc::invalid_graph,0,"conditional chart session is terminal, not resumable");
  report={};conditional_timer timer{report.execution.total_ns};report.execution.attempted=true;report.execution.workers_requested=workers;
  const auto serial=[&](bool fallback) noexcept {
    sampling_executor unused;const auto begin=clock_ns();
    const bool advanced=conditional_chart_session_->value.advance_parallel(quota,unused,{1,options_.score_bytes},
      report.session.progress,report.execution,err,options_.cancellation);
    const auto cause=err;const auto progress=report.session.progress;error ignored{};
    if(describe_rs_conditional_chart_session(report.session,ignored)){report.session.progress=progress;report.session.attempted=quota!=0;}
    report.session.total_ns=clock_ns()-begin;report.execution.workers_requested=workers;report.execution.serial_fallback=fallback;err=cause;return advanced;
  };
  if(workers==1||!quota||before.phase==rs_chart_session_phase::complete)return serial(false);
  memory_budget controller{options_.controller_bytes};sampling_batch_options execution_options{};
  execution_options.memory=&controller;execution_options.workers=workers;execution_options.aggregate_owned_bytes=options_.aggregate_bytes;
  sampling_executor_plan plan{};if(!sampling_executor::requirements(workers,execution_options,plan,err))return false;
  error nofit{};
  if(plan.owned_bytes>controller.limit()||!admission(controller.limit(),false,nofit))return serial(true);
  sampling_executor executor;if(!executor.initialize(workers,execution_options,err))return false;
  const auto begin=clock_ns();
  const bool advanced=conditional_chart_session_->value.advance_parallel(quota,executor,{workers,options_.score_bytes},
    report.session.progress,report.execution,err,options_.cancellation);
  const auto cause=err;const auto progress=report.session.progress;error ignored{};
  if(describe_rs_conditional_chart_session(report.session,ignored)){report.session.progress=progress;report.session.attempted=true;}
  report.session.total_ns=clock_ns()-begin;report.execution.runtime_control_bytes=plan.owned_bytes;
  report.execution.runtime_stack_bytes=plan.runtime.stack_bytes;err=cause;return advanced;
}
bool workspace::finish_rs_conditional_chart_session(const char* destination,rs_conditional_chart_session_handle handle,
    rs_fold_handle& output,resident_rs_conditional_session_report& report,error& err) noexcept {
  if(!valid_rs_conditional_chart_session(handle,err))return false;
  rs_conditional_chart_session_metrics current{};if(!conditional_chart_session_->value.inspect(current,err))return false;
  if(current.phase==rs_chart_session_phase::finished||!current.search.witness_verified||
     (current.retained_budget!=1&&current.retained_budget!=2))
    return fail(err,errc::invalid_graph,0,"conditional chart session cannot be finished");
  uint32_t slot{};if(!graph_slot(destination,slot,err))return false;
  resident_rs_conditional_session_report observed{};
  if(!describe_rs_conditional_chart_session(observed,err))return false;
  observed.attempted=true;report=observed;conditional_timer timer{report.total_ns};
  auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;
  auto* value=::new(allocation) rs_fold{};
  auto* backing=current.retained_budget==1?&conditional_chart_session_->primary->budget:&conditional_chart_session_->alternate->budget;
  const bool finished=conditional_chart_session_->value.finish(*value,observed.progress,err,options_.cancellation);
  if(!finished){value->~rs_fold();memory_->deallocate(value);report=observed;return false;}
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);object.fold=value;
  object.private_budget=backing;object.kind=object_kind::rs_fold;object.load_number=0;output={slot,object.generation,this};
  observed.result=output;observed.published=true;report=observed;reclaim_rs_budgets();return true;
}
bool workspace::checkpoint_rs_conditional_chart_builder(rs_conditional_chart_builder_handle handle,const char* path,
    rs_chart_persistence_limits limits,resident_rs_conditional_persistence_report& report,error& err) const noexcept {
  if(!valid_rs_conditional_chart_builder(handle,err)||!conditional_path(path,err))return false;
  if(!options_.score_bytes)return fail(err,errc::resource_limit,0,"conditional chart checkpoint needs a positive IO limit");
  uint64_t reservation{};
  if(!checked_add(reserved_bytes(),options_.score_bytes,reservation))return fail(err,errc::overflow,0,"conditional chart checkpoint reservation overflows");
  if(!admission(options_.score_bytes,false,err))return false;
  clamp_persistence(limits,options_);report={};report.builder=handle;report.bank=conditional_chart_builder_->bank;
  report.reserved_bytes=reservation;report.attempted=true;conditional_timer timer{report.total_ns};memory_budget io{options_.score_bytes};
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,stop},workspace_stop{options_.cancellation,stop};limits.cancellation=cancellation.get_token();
  const bool saved=conditional_chart_builder_->value.checkpoint(path,io,limits,report.persistence,err);
  report.domain=observed_budget(conditional_chart_builder_->domain->budget);report.io=observed_budget(io);
  report.published=saved&&report.persistence.published;return saved;
}
bool workspace::restore_rs_conditional_chart_builder(const char* name,rs_part_bank_handle bank,
    const rs_conditional_port_spec* plan,size_t plan_count,rs_chart_band band,const char* path,rs_chart_persistence_limits limits,
    rs_conditional_chart_builder_handle& output,resident_rs_conditional_persistence_report& report,error& err) noexcept {
  return restore_rs_conditional_chart_builder_impl(name,bank,plan,nullptr,plan_count,band,path,limits,output,report,err);
}
bool workspace::restore_rs_conditional_chart_builder_impl(const char* name,rs_part_bank_handle bank,
    const rs_conditional_port_spec* plan,const detail::conditional_preorder_spec* preorder,size_t plan_count,
    rs_chart_band band,const char* path,rs_chart_persistence_limits limits,
    rs_conditional_chart_builder_handle& output,resident_rs_conditional_persistence_report& report,error& err,
    bool accumulation,rs_conditional_accumulation_info* stream_output) noexcept {
  if(chart_builder_||conditional_chart_builder_)return fail(err,errc::invalid_graph,0,"an RS chart builder already exists; drop it before restore");
  if(chart_builder_generation_==__UINT64_MAX__)return fail(err,errc::resource_limit,0,"RS chart builder generation exhausted");
  uint32_t unused{};if(!graph_slot(name,unused,err,false)||!conditional_path(path,err))return false;
  const rs_fold* sources[65]{};size_t count{};
  if(!copy_rs_chart_builder_sources(bank,sources,65,count,err))return false;
  if(!conditional_roster(*this,bank,count,"conditional chart builder needs a carrier and donor",err))return false;
  if((plan_count&&((plan!=nullptr)==(preorder!=nullptr)))||plan_count>sources[0]->node_count()||!band.min_leaves||band.min_leaves>band.max_leaves)
    return fail(err,errc::invalid_graph,0,"invalid conditional chart marked plan or band");
  detail::conditional_bank_binding binding{};
  if(accumulation&&(!stream_output||!describe_conditional_accumulation_bank(bank,binding,err)))return false;
  if(!options_.controller_bytes||!options_.score_bytes)
    return fail(err,errc::resource_limit,0,"conditional chart restore needs positive domain, query and IO limits");
  uint64_t queries{},extra{},reservation{};
  if(!checked_mul(options_.score_bytes,2,queries)||!checked_add(queries,options_.controller_bytes,extra)||
     !checked_add(reserved_bytes(),extra,reservation))return fail(err,errc::overflow,0,"conditional chart restore reservation overflows");
  if(!admission(extra,false,err))return false;
  auto ceiling=workspace_ceiling(options_);
  if(!clamp_rs_chart_builder_source_limits(bank,ceiling,err))return false;
  clamp_persistence(limits,options_);report={};report.bank=bank;report.attempted=true;report.reserved_bytes=reservation;
  conditional_timer timer{report.total_ns};memory_budget query{options_.score_bytes},io{options_.score_bytes};
  conditional_budget_capture query_capture{query,report.query},io_capture{io,report.io};
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,stop},workspace_stop{options_.cancellation,stop};limits.cancellation=cancellation.get_token();
  buffer<rs_conditional_port_spec> mapped{query,true};plan_meter mapping{limits.work.max_work,0,false,limits.cancellation,err};
  if(preorder&&!map_preorder_plan(*sources[0],preorder,plan_count,query,mapped,mapping)) {
    (void)absorb_mapping(report.persistence,mapping,err);return false;
  }
  if(preorder&&!absorb_mapping(report.persistence,mapping,err))return false;
  const auto* selected=preorder?mapped.data():plan;limits.work.max_work-=mapping.work;
  auto* storage=memory_->allocate(sizeof(rs_budget_holder),err);if(!storage)return false;
  auto* backing=::new(storage) rs_budget_holder{options_.controller_bytes,rs_budgets_};rs_budgets_=backing;
  auto* allocation=memory_->allocate(sizeof(rs_conditional_chart_builder_owner),err);
  if(!allocation){reclaim_rs_budgets();return false;}
  auto* owner=::new(allocation) rs_conditional_chart_builder_owner{};
  owner->bank=bank;owner->domain=backing;memcpy(owner->name,name,strlen(name)+1);
  rs_conditional_chart_persistence_metrics native_report{};
  rs_conditional_accumulation_state sampled{};
  bool restored=rs_conditional_chart_detail::configuration_access::restore_archive(owner->value,*sources[0],sources+1,count-1,
    selected,plan_count,band,path,backing->budget,query,io,limits,native_report,err,
    accumulation?&binding:nullptr,accumulation?&sampled:nullptr,accumulation?&ceiling:nullptr,
    accumulation?options_.output_bytes:0);
  report.persistence=native_report;mapped=buffer<rs_conditional_port_spec>{query,true};
  if(preorder&&!absorb_mapping(report.persistence,mapping,err))restored=false;
  rs_conditional_chart_detail::configuration configuration{};
  if(restored)restored=rs_conditional_chart_detail::configuration_access::builder(owner->value,configuration,err);
  if(restored&&!within_ceiling(configuration.limits,ceiling)) {
    restored=false;fail(err,errc::resource_limit,0,"conditional chart restored builder exceeds current workspace or bank limits");
  }
  if(restored&&accumulation){
    rs_part_family_limits frozen{{.work={sampled.max_work},.max_classes=sampled.max_classes,.tile_classes=sampled.tile_classes},
      sampled.max_sources,sampled.max_options,sampled.max_derivations};
    if(!within_ceiling(frozen,ceiling)||!within_ceiling(frozen,configuration.limits)||
       sampled.bank_controller_limit_bytes!=binding.controller_limit||sampled.domain_limit_bytes!=backing->budget.limit()||
       sampled.query_limit_bytes!=options_.score_bytes||sampled.proposal_output_limit_bytes!=options_.output_bytes){
      restored=false;fail(err,errc::resource_limit,0,"conditional accumulation frozen caps or byte roles differ from this workspace");
    }
  }
  if(restored&&cancellation.stop_requested()) {
    restored=false;report.persistence.cancelled=true;
    fail(err,errc::resource_limit,report.persistence.work,"conditional chart restore cancelled before workspace publication");
  }
  report.domain=observed_budget(backing->budget);report.query=observed_budget(query);report.io=observed_budget(io);
  if(!restored) {
    owner->~rs_conditional_chart_builder_owner();memory_->deallocate(owner);reclaim_rs_budgets();
    report.domain.current_bytes=0;report.persistence.completed=report.persistence.restored=report.persistence.published=false;
    report.persistence.builder.owner.ready=false;return false;
  }
  owner->band=configuration.band;owner->limits=configuration.limits;owner->limits.kernel.cancellation={};
  if(accumulation){
    owner->accumulation=sampled;rs_conditional_accumulation_info info{};
    info.builder={chart_builder_generation_,this};info.bank=bank;info.stream=sampled;
    info.current_bank_version=binding.version;info.current_builder_version=configuration.number;info.current=true;
    *stream_output=info;
  }
  conditional_chart_builder_=owner;output={chart_builder_generation_,this};report.builder=output;
  report.reserved_bytes=reserved_bytes();report.published=true;return true;
}
bool workspace::checkpoint_rs_conditional_chart_accumulation(rs_conditional_chart_builder_handle handle,const char* path,
    rs_chart_persistence_limits limits,resident_rs_conditional_accumulation_persistence_report& report,error& err) const noexcept {
  rs_conditional_accumulation_info info{};
  if(!inspect_rs_conditional_chart_accumulation(handle,info,err)||!conditional_path(path,err))return false;
  if(!info.stream.configured)return fail(err,errc::unsupported,0,"conditional accumulation is not configured");
  if(!info.current)return fail(err,errc::invalid_graph,0,"conditional accumulation checkpoint basis is stale");
  detail::conditional_bank_binding binding{};if(!describe_conditional_accumulation_bank(info.bank,binding,err))return false;
  if(!options_.score_bytes)return fail(err,errc::resource_limit,0,"conditional accumulation checkpoint needs IO storage");
  uint64_t reserved{};if(!checked_add(reserved_bytes(),options_.score_bytes,reserved))
    return fail(err,errc::overflow,0,"conditional accumulation checkpoint reservation overflows");
  if(!admission(options_.score_bytes,false,err))return false;
  clamp_persistence(limits,options_);report={};report.stream=info;
  auto& result=report.persistence;result.bank=info.bank;result.builder=handle;result.attempted=true;result.reserved_bytes=reserved;
  conditional_timer timer{result.total_ns};memory_budget io{options_.score_bytes};
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,stop},workspace_stop{options_.cancellation,stop};limits.cancellation=cancellation.get_token();
  const auto& owner=*conditional_chart_builder_;
  const bool saved=rs_conditional_chart_detail::configuration_access::checkpoint_archive(owner.value,path,io,limits,
    result.persistence,err,&binding,&info.stream);
  result.io=observed_budget(io);result.domain=observed_budget(owner.domain->budget);
  result.published=saved&&result.persistence.published;return saved;
}
bool workspace::restore_rs_conditional_chart_accumulation(const char* name,rs_part_bank_handle bank,
    const rs_conditional_port_spec* plan,size_t count,rs_chart_band band,const char* path,rs_chart_persistence_limits limits,
    rs_conditional_chart_builder_handle& output,resident_rs_conditional_accumulation_persistence_report& report,error& err) noexcept {
  resident_rs_conditional_persistence_report observed{};rs_conditional_accumulation_info stream{};
  const bool restored=restore_rs_conditional_chart_builder_impl(name,bank,plan,nullptr,count,band,path,limits,
    output,observed,err,true,&stream);
  if(!restored&&!observed.attempted)return false;
  report.persistence=observed;report.stream=stream;return restored;
}
bool workspace::checkpoint_rs_conditional_chart_session(rs_conditional_chart_session_handle handle,const char* path,
    rs_chart_persistence_limits limits,resident_rs_conditional_persistence_report& report,error& err) const noexcept {
  if(!valid_rs_conditional_chart_session(handle,err)||!conditional_path(path,err))return false;
  rs_conditional_chart_session_metrics current{};
  if(!conditional_chart_session_->value.inspect(current,err))return false;
  if(current.phase!=rs_chart_session_phase::paused)
    return fail(err,errc::invalid_graph,0,"conditional chart checkpoint needs a paused session");
  if(!options_.score_bytes)return fail(err,errc::resource_limit,0,"conditional chart checkpoint needs a positive IO limit");
  uint64_t reservation{};
  if(!checked_add(reserved_bytes(),options_.score_bytes,reservation))return fail(err,errc::overflow,0,"conditional chart checkpoint reservation overflows");
  if(!admission(options_.score_bytes,false,err))return false;
  clamp_persistence(limits,options_);report={};report.session=handle;report.bank=conditional_chart_session_->bank;
  report.attempted=true;report.reserved_bytes=reservation;conditional_timer timer{report.total_ns};memory_budget io{options_.score_bytes};
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,stop},workspace_stop{options_.cancellation,stop};limits.cancellation=cancellation.get_token();
  const bool saved=conditional_chart_session_->value.checkpoint(path,io,limits,report.persistence,err);
  report.primary=observed_budget(conditional_chart_session_->primary->budget);report.alternate=observed_budget(conditional_chart_session_->alternate->budget);
  report.domain=observed_budget(conditional_chart_session_->domain);report.query=observed_budget(conditional_chart_session_->query);report.io=observed_budget(io);
  report.published=saved&&report.persistence.published;return saved;
}
bool workspace::restore_rs_conditional_chart_session(const char* name,rs_part_bank_handle bank,
    const rs_conditional_port_spec* plan,size_t plan_count,rs_chart_band band,const char* path,rs_chart_persistence_limits limits,
    rs_conditional_chart_session_handle& output,resident_rs_conditional_persistence_report& report,error& err) noexcept {
  return restore_rs_conditional_chart_session_impl(name,bank,plan,nullptr,plan_count,band,path,limits,output,report,err);
}
bool workspace::restore_rs_conditional_chart_session_impl(const char* name,rs_part_bank_handle bank,
    const rs_conditional_port_spec* plan,const detail::conditional_preorder_spec* preorder,size_t plan_count,
    rs_chart_band band,const char* path,rs_chart_persistence_limits limits,
    rs_conditional_chart_session_handle& output,resident_rs_conditional_persistence_report& report,error& err) noexcept {
  if(spr_session_||descent_session_||chart_session_||conditional_chart_session_)
    return fail(err,errc::invalid_graph,0,"an RS controller already exists; drop it before restore");
  if(chart_session_generation_==__UINT64_MAX__)return fail(err,errc::resource_limit,0,"RS chart session generation exhausted");
  uint32_t unused{};if(!graph_slot(name,unused,err,false)||!conditional_path(path,err))return false;
  const rs_fold* sources[65]{};size_t count{};
  if(!copy_rs_chart_builder_sources(bank,sources,65,count,err))return false;
  if(!conditional_roster(*this,bank,count,"conditional chart restore needs a carrier and donor",err))return false;
  if((plan_count&&((plan!=nullptr)==(preorder!=nullptr)))||plan_count>sources[0]->node_count()||!band.min_leaves||band.min_leaves>band.max_leaves)
    return fail(err,errc::invalid_graph,0,"invalid conditional chart marked plan or band");
  if(!options_.controller_bytes||!options_.score_bytes||!options_.output_bytes)
    return fail(err,errc::resource_limit,0,"conditional chart restore needs positive domain, query, IO and output limits");
  uint64_t outputs{},queries{},extra{},reservation{};
  if(!checked_mul(options_.output_bytes,2,outputs)||!checked_mul(options_.score_bytes,2,queries)||
     !checked_add(outputs,queries,extra)||!checked_add(extra,options_.controller_bytes,extra)||
     !checked_add(reserved_bytes(),extra,reservation))return fail(err,errc::overflow,0,"conditional chart session restore reservation overflows");
  if(!admission(extra,false,err))return false;
  auto ceiling=workspace_ceiling(options_);
  if(!clamp_rs_chart_builder_source_limits(bank,ceiling,err))return false;
  clamp_persistence(limits,options_);report={};report.bank=bank;report.attempted=true;report.reserved_bytes=reservation;
  conditional_timer timer{report.total_ns};
  auto* first=memory_->allocate(sizeof(rs_budget_holder),err);if(!first)return false;
  auto* primary=::new(first) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=primary;
  auto* second=memory_->allocate(sizeof(rs_budget_holder),err);if(!second){reclaim_rs_budgets();return false;}
  auto* alternate=::new(second) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=alternate;
  auto* allocation=memory_->allocate(sizeof(rs_conditional_chart_session_owner),err);if(!allocation){reclaim_rs_budgets();return false;}
  auto* owner=::new(allocation) rs_conditional_chart_session_owner{options_.controller_bytes,options_.score_bytes};
  owner->bank=bank;owner->primary=primary;owner->alternate=alternate;memcpy(owner->name,name,strlen(name)+1);
  memory_budget io{options_.score_bytes};const load_options primary_options{.memory=&primary->budget,.storage=options_.storage,.workers=1,
    .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,stop},workspace_stop{options_.cancellation,stop};limits.cancellation=cancellation.get_token();
  bool restored=[&]() noexcept {
    buffer<rs_conditional_port_spec> mapped{owner->query,true};plan_meter mapping{limits.work.max_work,0,false,limits.cancellation,err};
    if(preorder&&!map_preorder_plan(*sources[0],preorder,plan_count,owner->query,mapped,mapping)) {
      (void)absorb_mapping(report.persistence,mapping,err);return false;
    }
    const auto* selected=preorder?mapped.data():plan;limits.work.max_work-=mapping.work;
    rs_conditional_chart_persistence_metrics native_report{};
    bool result=owner->value.restore(*sources[0],sources+1,count-1,selected,plan_count,band,path,primary_options,alternate->budget,
      owner->domain,owner->query,io,limits,native_report,err);
    report.persistence=native_report;
    if(preorder&&!absorb_mapping(report.persistence,mapping,err))result=false;
    return result;
  }();
  rs_conditional_chart_detail::configuration configuration{};
  if(restored)restored=rs_conditional_chart_detail::configuration_access::session(owner->value,configuration,owner->limits,err);
  if(restored&&(!within_ceiling(configuration.limits,ceiling)||!within_ceiling(owner->limits.family,ceiling))) {
    restored=false;fail(err,errc::resource_limit,0,"conditional chart restored session exceeds current workspace or bank limits");
  }
  if(restored)restored=rs_conditional_chart_detail::configuration_access::session_costs(owner->value,
    owner->projection_work,owner->projection_copy_bytes,owner->shared_domain_bytes,err);
  if(restored&&cancellation.stop_requested()) {
    restored=false;report.persistence.cancelled=true;
    fail(err,errc::resource_limit,report.persistence.work,"conditional chart restore cancelled before workspace publication");
  }
  report.primary=observed_budget(primary->budget);report.alternate=observed_budget(alternate->budget);
  report.domain=observed_budget(owner->domain);report.query=observed_budget(owner->query);report.io=observed_budget(io);
  if(!restored) {
    owner->~rs_conditional_chart_session_owner();memory_->deallocate(owner);reclaim_rs_budgets();
    report.primary.current_bytes=report.alternate.current_bytes=report.domain.current_bytes=report.query.current_bytes=0;
    report.persistence.completed=report.persistence.restored=report.persistence.published=false;report.persistence.session={};return false;
  }
  owner->band=configuration.band;owner->limits.family.kernel.cancellation={};
  conditional_chart_session_=owner;output={chart_session_generation_,this};report.session=output;
  report.reserved_bytes=reserved_bytes();report.published=true;return true;
}
bool detail::conditional_plan_access::begin(workspace& owner,const char* name,rs_part_bank_handle bank,
    const conditional_preorder_spec* plan,size_t count,rs_chart_band band,rs_part_family_limits limits,
    rs_conditional_chart_builder_handle& output,resident_rs_conditional_builder_report& report,error& err) noexcept {
  return owner.begin_rs_conditional_chart_builder_impl(name,bank,nullptr,plan,count,band,limits,output,report,err);
}
bool detail::conditional_plan_access::begin_accumulation(workspace& owner,rs_conditional_chart_builder_handle builder,
    uint64_t seed,uint64_t draws,rs_chart_band band,uint64_t max_work,
    resident_rs_conditional_accumulation_report& report,error& err) noexcept {
  rs_context_limits request{.work={max_work},.max_classes=owner.options_.max_active_sites,.tile_classes=owner.options_.tile_sites};
  return owner.begin_rs_conditional_chart_accumulation(builder,seed,draws,band,request,report,err);
}
bool detail::conditional_plan_access::restore_builder(workspace& owner,const char* name,rs_part_bank_handle bank,
    const conditional_preorder_spec* plan,size_t count,rs_chart_band band,const char* path,rs_chart_persistence_limits limits,
    rs_conditional_chart_builder_handle& output,resident_rs_conditional_persistence_report& report,error& err) noexcept {
  return owner.restore_rs_conditional_chart_builder_impl(name,bank,nullptr,plan,count,band,path,limits,output,report,err);
}
bool detail::conditional_plan_access::restore_session(workspace& owner,const char* name,rs_part_bank_handle bank,
    const conditional_preorder_spec* plan,size_t count,rs_chart_band band,const char* path,rs_chart_persistence_limits limits,
    rs_conditional_chart_session_handle& output,resident_rs_conditional_persistence_report& report,error& err) noexcept {
  return owner.restore_rs_conditional_chart_session_impl(name,bank,nullptr,plan,count,band,path,limits,output,report,err);
}
bool detail::conditional_plan_access::restore_accumulation(workspace& owner,const char* name,rs_part_bank_handle bank,
    const conditional_preorder_spec* plan,size_t count,rs_chart_band band,const char* path,rs_chart_persistence_limits limits,
    rs_conditional_chart_builder_handle& output,resident_rs_conditional_accumulation_persistence_report& report,error& err) noexcept {
  resident_rs_conditional_persistence_report observed{};rs_conditional_accumulation_info stream{};
  const bool restored=owner.restore_rs_conditional_chart_builder_impl(name,bank,nullptr,plan,count,band,path,limits,
    output,observed,err,true,&stream);
  if(!restored&&!observed.attempted)return false;
  report.persistence=observed;report.stream=stream;return restored;
}
} // namespace ogi_phylo::larch3
