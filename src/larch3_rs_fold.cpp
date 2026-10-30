#include <ogi_phylo/larch3.hpp>
#include "larch3_workspace_detail.hpp"
#include "native_writer_internal.hpp"

namespace ogi_phylo::larch3 {
namespace {
bool valid_fold_name(const char* name) noexcept {
  if(!name||!*name)return false;
  const auto letter=[](unsigned char c){return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='_';};
  if(!letter(static_cast<unsigned char>(*name)))return false;
  for(size_t i=0;name[i];++i)if(i>=63||(!letter(static_cast<unsigned char>(name[i]))&&!(name[i]>='0'&&name[i]<='9')))return false;
  return true;
}
resident_sample_budget budget_metrics(const memory_budget& budget) noexcept {
  return {budget.limit(),budget.current(),budget.peak(),budget.scratch_peak(),budget.allocation_count(),budget.tracked_copy_bytes()};
}
struct timer {uint64_t& out;uint64_t start{clock_ns()};~timer(){out=clock_ns()-start;}};
bool select_part_anchor(const rs_fold& carrier,uint64_t leaves,const byte_view* descendant,
    const rs_context_limits& limits,uint64_t& cut,uint64_t& work,uint64_t& selector_work,
    bool& cancelled,bool joint,error& err) noexcept {
  const auto take=[&]() noexcept {
    if(limits.cancellation.stop_requested()){
      cancelled=true;return fail(err,errc::resource_limit,work,joint?"RS part joint selector cancelled":"RS part selector cancelled");
    }
    if(work==limits.work.max_work)return fail(err,errc::resource_limit,work,
      joint?"RS part joint selector work limit reached":"RS part selector work limit reached");
    ++work;++selector_work;return true;
  };
  uint64_t named=__UINT64_MAX__;
  if(descendant){
    if(!descendant->size||!descendant->data)
      return fail(err,errc::malformed,0,"RS part descendant name must be nonempty");
    for(uint64_t rank=0;rank<carrier.observations().leaf_count();++rank){
      if(!take())return false;
      const auto name=carrier.name(rank);if(name.size!=descendant->size)continue;
      bool equal=true;
      for(size_t i=0;i<name.size;++i){if(!take())return false;if(name.data[i]!=descendant->data[i]){equal=false;break;}}
      if(equal){named=rank;break;}
    }
    if(named==__UINT64_MAX__)return fail(err,errc::unsupported,0,"RS part descendant name is absent from the carrier");
  }
  for(uint64_t id=0;id<carrier.node_count();++id){
    if(!take())return false;
    const auto* node=carrier.node(id);
    if(id==carrier.root()||node->logical_leaf!=__UINT64_MAX__||node->clade.count!=leaves)continue;
    if(descendant){
      bool contains{};auto members=carrier.begin_clade(id);uint64_t rank{};
      while(carrier.next_clade(members,rank)){
        if(!take())return false;
        if(rank==named){contains=true;break;}
        if(rank>named)break;
      }
      if(!contains)continue;
    }
    if(cut!=__UINT64_MAX__)return fail(err,errc::unsupported,leaves,
      descendant?"RS part named selector is ambiguous":"RS part cardinality selector is ambiguous");
    cut=id;
  }
  if(cut==__UINT64_MAX__)return fail(err,errc::unsupported,leaves,
    descendant?"RS part named selector has no proper internal clade":"RS part cardinality selector has no proper internal clade");
  return true;
}
void clamp_bank_kernel(rs_context_limits& limits,const workspace_options& options) noexcept {
  if(limits.work.max_work>options.max_node_site_work)limits.work.max_work=options.max_node_site_work;
  if(limits.max_classes>options.max_active_sites)limits.max_classes=options.max_active_sites;
  if(limits.tile_classes>options.tile_sites)limits.tile_classes=options.tile_sites;
}
bool bank_work(const rs_context_limits& limits,uint64_t& work,bool& cancelled,error& err) noexcept {
  if(limits.cancellation.stop_requested()){
    cancelled=true;return fail(err,errc::resource_limit,work,"RS part bank cancelled");
  }
  if(work==limits.work.max_work)return fail(err,errc::resource_limit,work,"RS part bank work limit reached");
  ++work;return true;
}
void withdraw_bank_preparation(rs_part_family_metrics& preparation,const error& err,bool cancelled) noexcept {
  preparation.prepared=preparation.seed_verified=false;
  preparation.seed_score=preparation.seed_ua_score=0;
  preparation.seed_verification.completed=false;
  preparation.seed_verification.score=preparation.seed_verification.ua_score=0;
  preparation.context.prepared=false;
  preparation.context.baseline_total=preparation.context.baseline_ua=preparation.context.identity_total=0;
  preparation.status=err.code==errc::resource_limit?rs_status::incomplete:
    err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
  preparation.cancelled=preparation.cancelled||cancelled;
  preparation.context.status=preparation.status;
  preparation.context.cancelled=preparation.context.cancelled||cancelled;
  if(preparation.seed_verification.prepared)preparation.seed_verification.status=preparation.status;
}
}

// The version owns stable wrappers, never workspace source handles. All old
// and staged version allocations share this one controller limit. Native
// family construction remains unchanged and owns its own contributor pins.
struct workspace::rs_part_bank_owner {
  struct version {
    memory_budget* memory{};
    rs_fold carrier{};
    buffer<rs_fold*> donors;
    rs_part_family family{};
    rs_part_family_metrics metrics{};
    uint64_t number{},cut{};
    explicit version(memory_budget& budget) noexcept:memory{&budget},donors{budget}{}
    ~version(){for(auto* donor:donors){donor->~rs_fold();memory->deallocate(donor);}}
  };
  char name[64]{};
  memory_budget controller;
  rs_part_family_limits limits{};
  version* active{};
  explicit rs_part_bank_owner(uint64_t bytes) noexcept:controller{bytes}{}
  ~rs_part_bank_owner(){destroy(active);}
  void destroy(version* value) noexcept {
    if(value){value->~version();controller.deallocate(value);}
  }
  bool stage(const rs_fold& carrier,const version* previous,const rs_fold* incoming,uint64_t cut,
      rs_context_limits kernel,memory_budget& query,version*& staged,resident_rs_part_bank_report& report,error& err) noexcept {
    auto* allocation=controller.allocate(sizeof(version),err);if(!allocation)return false;
    staged=::new(allocation) version{controller};staged->cut=cut;
    if(!bank_work(kernel,report.work,report.cancelled,err)||!staged->carrier.share_from(carrier,err))return false;
    controller.note_copy(sizeof(rs_fold*));
    const auto pin=[&](const rs_fold& source) noexcept {
      if(!bank_work(kernel,report.work,report.cancelled,err))return false;
      auto* donor_allocation=controller.allocate(sizeof(rs_fold),err);if(!donor_allocation)return false;
      auto* shared=::new(donor_allocation) rs_fold{};
      if(!shared->share_from(source,err)){shared->~rs_fold();controller.deallocate(shared);return false;}
      if(!staged->donors.push(shared,err)){shared->~rs_fold();controller.deallocate(shared);return false;}
      controller.note_copy(sizeof(rs_fold*));return true;
    };
    if(previous)for(const auto* donor:previous->donors)if(!pin(*donor))return false;
    if(incoming&&!pin(*incoming))return false;
    buffer<const rs_fold*> sources{query,true};
    for(const auto* donor:staged->donors){
      if(!bank_work(kernel,report.work,report.cancelled,err)||!sources.push(donor,err))return false;
      query.note_copy(sizeof(rs_fold*));
    }
    auto construction=limits;construction.kernel=kernel;
    construction.kernel.work.max_work=kernel.work.max_work-report.work;
    const bool built=staged->family.initialize(staged->carrier,cut,sources.data(),sources.size(),controller,query,
      construction,report.preparation,err);
    if(!checked_add(report.work,report.preparation.work,report.work))
      return fail(err,errc::overflow,0,"RS part bank construction work overflows");
    if(report.work>kernel.work.max_work)return fail(err,errc::overflow,0,"RS part bank exceeded work cap");
    if(!built)return false;
    staged->metrics=report.preparation;
    if(kernel.cancellation.stop_requested()){
      report.cancelled=true;return fail(err,errc::resource_limit,report.work,"RS part bank cancelled before publication");
    }
    return true;
  }
};

const char* workspace::rs_part_bank_name() const noexcept {return part_bank_?part_bank_->name:nullptr;}
uint64_t workspace::rs_part_bank_reserved_bytes() const noexcept {return part_bank_?part_bank_->controller.limit():0;}
uint64_t workspace::rs_part_bank_owned_bytes() const noexcept {return part_bank_?part_bank_->controller.current():0;}
uint64_t workspace::rs_part_bank_peak_bytes() const noexcept {return part_bank_?part_bank_->controller.peak():0;}
void workspace::clear_rs_part_bank() noexcept {
  if(part_bank_){part_bank_->~rs_part_bank_owner();memory_->deallocate(part_bank_);part_bank_=nullptr;}
  if(part_bank_generation_!=__UINT64_MAX__)++part_bank_generation_;
  reclaim_rs_budgets();
}
bool workspace::lookup_rs_part_bank(const char* name,rs_part_bank_handle& result,error& err) const noexcept {
  if(!valid_fold_name(name))return fail(err,errc::malformed,0,"invalid RS part bank name");
  if(!part_bank_||strcmp(part_bank_->name,name))return fail(err,errc::invalid_graph,0,"unknown RS part bank");
  result={part_bank_generation_,this};return true;
}
bool workspace::inspect_rs_part_bank(rs_part_bank_handle handle,rs_part_bank_stats& result,error& err) const noexcept {
  if(handle.owner!=this||!part_bank_||handle.generation!=part_bank_generation_)
    return fail(err,errc::invalid_graph,0,"invalid, foreign or stale RS part bank handle");
  const auto& active=*part_bank_->active;rs_part_bank_stats stats{};
  stats.handle=handle;stats.version=active.number;stats.anchor_cut=active.cut;stats.donor_count=active.donors.size();
  stats.family=active.metrics;stats.controller=budget_metrics(part_bank_->controller);
  stats.owned_bytes=part_bank_->controller.current();stats.reserved_bytes=part_bank_->controller.limit();result=stats;return true;
}
bool workspace::retire_rs_part_bank(rs_part_bank_handle handle,error& err) noexcept {
  rs_part_bank_stats stats{};if(!inspect_rs_part_bank(handle,stats,err))return false;
  clear_rs_part_bank();return true;
}
bool workspace::begin_rs_part_bank(const char* name,rs_fold_handle carrier_handle,rs_part_anchor_selector selector,
    rs_part_family_limits limits,rs_part_bank_handle& result,resident_rs_part_bank_report& report,error& err) noexcept {
  report={};report.source=carrier_handle;timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(!valid_fold_name(name))return fail(err,errc::malformed,0,"invalid RS part bank name");
  if(part_bank_)return fail(err,errc::invalid_graph,0,"one RS part bank is already present; retire it first");
  if(part_bank_generation_==__UINT64_MAX__)return fail(err,errc::overflow,0,"RS part bank generation exhausted");
  for(const auto& object:objects_)if(object.occupied()&&!strcmp(object.name,name))
    return fail(err,errc::invalid_graph,0,"RS part bank name is occupied by an object");
  run_handle run{};error ignored{};
  if(lookup_run(name,run,ignored))return fail(err,errc::invalid_graph,0,"RS part bank name is occupied by a retained search");
  if(merger_name()&&!strcmp(merger_name(),name))return fail(err,errc::invalid_graph,0,"RS part bank name is occupied by a retained merger");
  const auto* carrier=rs_fold_view(carrier_handle,err);if(!carrier)return false;
  if(!selector.leaves||carrier->metrics().root_union)
    return fail(err,errc::unsupported,selector.leaves,"RS part bank needs a positive proper clade and fixed carrier");
  clamp_bank_kernel(limits.kernel,options_);
  const rs_part_family_limits ceilings{};
  if(limits.max_sources>ceilings.max_sources)limits.max_sources=ceilings.max_sources;
  if(limits.max_options>ceilings.max_options)limits.max_options=ceilings.max_options;
  if(limits.max_derivations>ceilings.max_derivations)limits.max_derivations=ceilings.max_derivations;
  auto& kernel=limits.kernel;report.max_work=kernel.work.max_work;report.max_classes=kernel.max_classes;report.tile_classes=kernel.tile_classes;
  ogi::stop_source cancellation{};const auto request_stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{kernel.cancellation,request_stop};ogi::stop_callback workspace_stop{options_.cancellation,request_stop};
  kernel.cancellation=cancellation.get_token();report.attempted=true;
  uint64_t cut=__UINT64_MAX__;
  if(!select_part_anchor(*carrier,selector.leaves,&selector.descendant,kernel,cut,report.work,report.selector_work,report.cancelled,true,err))return false;
  if(!options_.controller_bytes||!options_.score_bytes)return fail(err,errc::resource_limit,0,"RS part bank needs positive controller/query budgets");
  uint64_t extra{};
  if(!checked_add(options_.controller_bytes,options_.score_bytes,extra)||!checked_add(reserved_bytes(),extra,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS part bank reservations overflow");
  if(!admission(extra,false,err))return false;
  memory_budget query{options_.score_bytes};rs_part_bank_owner* owner{};rs_part_bank_owner::version* staged{};
  bool prepared=[&]() noexcept {
    auto* allocation=memory_->allocate(sizeof(rs_part_bank_owner),err);if(!allocation)return false;
    owner=::new(allocation) rs_part_bank_owner{options_.controller_bytes};
    owner->limits=limits;owner->limits.kernel.cancellation={};
    return owner->stage(*carrier,nullptr,nullptr,cut,kernel,query,staged,report,err);
  }();
  if(prepared&&cancellation.stop_requested()){
    prepared=false;report.cancelled=true;fail(err,errc::resource_limit,report.work,"RS part bank cancelled before publication");
  }
  if(!prepared){
    if(owner){owner->destroy(staged);report.controller=budget_metrics(owner->controller);owner->~rs_part_bank_owner();memory_->deallocate(owner);}
    report.query=budget_metrics(query);report.cancelled=report.cancelled||cancellation.stop_requested()||report.preparation.cancelled;
    withdraw_bank_preparation(report.preparation,err,report.cancelled);reclaim_rs_budgets();return false;
  }
  staged->number=1;owner->active=staged;memcpy(owner->name,name,strlen(name)+1);part_bank_=owner;
  result={part_bank_generation_,this};report.bank=result;
  (void)inspect_rs_part_bank(result,report.after,err);report.controller=report.after.controller;report.query=budget_metrics(query);
  report.completed=report.published=report.changed=true;return true;
}
bool workspace::add_rs_part_bank(rs_part_bank_handle handle,rs_fold_handle donor_handle,rs_context_limits kernel,
    resident_rs_part_bank_report& report,error& err) noexcept {
  report={};report.bank=handle;report.source=donor_handle;timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(!inspect_rs_part_bank(handle,report.before,err))return false;
  report.after=report.before;report.controller=report.before.controller;
  const auto* donor=rs_fold_view(donor_handle,err);if(!donor)return false;
  clamp_bank_kernel(kernel,options_);report.max_work=kernel.work.max_work;report.max_classes=kernel.max_classes;report.tile_classes=kernel.tile_classes;
  if(!options_.score_bytes)return fail(err,errc::resource_limit,0,"RS part bank add needs a positive query budget");
  if(!checked_add(reserved_bytes(),options_.score_bytes,report.reserved_bytes))return fail(err,errc::overflow,0,"RS part bank add reservations overflow");
  if(!admission(options_.score_bytes,false,err))return false;
  auto& owner=*part_bank_;auto* previous=owner.active;
  // The carrier is separate from the external source cap. Reject before any
  // stage allocation when the actual ordered donor slice cannot be admitted.
  if(previous->donors.size()>=owner.limits.max_sources)
    return fail(err,errc::resource_limit,previous->donors.size(),"RS part bank source limit reached");
  ogi::stop_source cancellation{};const auto request_stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{kernel.cancellation,request_stop};ogi::stop_callback workspace_stop{options_.cancellation,request_stop};
  kernel.cancellation=cancellation.get_token();report.attempted=true;
  memory_budget query{options_.score_bytes};rs_part_bank_owner::version* staged{};
  bool prepared=owner.stage(previous->carrier,previous,donor,previous->cut,kernel,query,staged,report,err);
  if(prepared&&cancellation.stop_requested()){
    prepared=false;report.cancelled=true;fail(err,errc::resource_limit,report.work,"RS part bank cancelled before publication");
  }
  if(prepared){
    report.changed=staged->metrics.slot_options[0]!=previous->metrics.slot_options[0]||
      staged->metrics.slot_options[1]!=previous->metrics.slot_options[1];
    if(report.changed){
      if(previous->number==__UINT64_MAX__){prepared=false;fail(err,errc::overflow,0,"RS part bank version exhausted");}
      else if(cancellation.stop_requested()){
        prepared=false;report.cancelled=true;fail(err,errc::resource_limit,report.work,"RS part bank cancelled before publication");
      }else{staged->number=previous->number+1;owner.active=staged;staged=previous;report.published=true;}
    }else if(cancellation.stop_requested()){
      prepared=false;report.cancelled=true;fail(err,errc::resource_limit,report.work,"RS part bank cancelled before completion");
    }
  }
  owner.destroy(staged);report.query=budget_metrics(query);report.controller=budget_metrics(owner.controller);
  report.cancelled=report.cancelled||cancellation.stop_requested()||report.preparation.cancelled;
  if(!prepared){report.changed=false;withdraw_bank_preparation(report.preparation,err,report.cancelled);}
  error inspect_error{};(void)inspect_rs_part_bank(handle,report.after,inspect_error);
  report.completed=prepared;reclaim_rs_budgets();return prepared;
}
bool workspace::create_rs_part_bank_joint(const char* destination,rs_part_bank_handle handle,rs_part_joint_limits limits,
    rs_fold_handle& result,resident_rs_part_bank_query_report& report,error& err) noexcept {
  report={};report.bank=handle;timer elapsed{report.total_ns};reclaim_rs_budgets();
  report.optimization.cache_requested=limits.cache_right;
  report.optimization.bound_early_cut_requested=limits.bound_early_cut;
  if(!inspect_rs_part_bank(handle,report.family,err))return false;
  if(limits.cache_right&&!limits.bnb)return fail(err,errc::invalid_graph,0,"RS part RIGHT cache requires BnB");
  if(limits.bound_early_cut&&(!limits.bnb||!limits.cache_right))return fail(err,errc::invalid_graph,0,"RS part early bound cutoff requires cached BnB");
  auto& kernel=limits.kernel;clamp_bank_kernel(kernel,options_);
  report.max_work=kernel.work.max_work;report.max_classes=kernel.max_classes;report.tile_classes=kernel.tile_classes;
  uint32_t slot{};if(!graph_slot(destination,slot,err))return false;
  if(!options_.score_bytes||!options_.output_bytes)return fail(err,errc::resource_limit,0,"RS part bank query needs positive output/query budgets");
  uint64_t extra{};
  if(!checked_add(options_.output_bytes,options_.score_bytes,extra)||!checked_add(reserved_bytes(),extra,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS part bank query reservations overflow");
  if(!admission(extra,false,err))return false;
  ogi::stop_source cancellation{};const auto request_stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{kernel.cancellation,request_stop};ogi::stop_callback workspace_stop{options_.cancellation,request_stop};
  kernel.cancellation=cancellation.get_token();report.attempted=true;
  memory_budget query{options_.score_bytes};memory_budget* output{};rs_fold* value{};
  const bool prepared=[&]() noexcept {
    auto* budget_allocation=memory_->allocate(sizeof(rs_budget_holder),err);if(!budget_allocation)return false;
    auto* holder=::new(budget_allocation) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=holder;output=&holder->budget;
    auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;
    value=::new(allocation) rs_fold{};
    const load_options out{.memory=output,.storage=options_.storage,.workers=1,.max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    const bool optimized=part_bank_->active->family.optimize(*value,out,query,limits,report.optimization,err);
    report.work=report.optimization.work;if(!optimized)return false;
    if(cancellation.stop_requested())return fail(err,errc::resource_limit,report.work,"RS part bank query cancelled before publication");
    return true;
  }();
  report.query=budget_metrics(query);if(output)report.output=budget_metrics(*output);
  report.cancelled=cancellation.stop_requested()||report.optimization.cancelled;
  if(!prepared){
    if(value){value->~rs_fold();memory_->deallocate(value);}reclaim_rs_budgets();report.output.current_bytes=0;
    auto& optimization=report.optimization;
    optimization.completed=optimization.optimal=optimization.verified=optimization.selected_identity=optimization.improved=false;
    optimization.baseline_total=optimization.score=optimization.ua_score=0;optimization.selected_derivation=__UINT64_MAX__;
    optimization.choices[0]=optimization.choices[1]=0;
    optimization.identity_verification.completed=false;optimization.identity_verification.score=optimization.identity_verification.ua_score=0;
    auto& display=optimization.final_display;display.completed=display.materialized=display.verified=false;
    display.contextual_total=display.score=display.ua_score=0;display.verification.completed=false;
    display.verification.score=display.verification.ua_score=0;
    optimization.status=err.code==errc::resource_limit?rs_status::incomplete:err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
    optimization.cancelled=report.cancelled;display.status=optimization.status;
    if(optimization.identity_verification.prepared)optimization.identity_verification.status=optimization.status;
    if(display.verification.prepared)display.verification.status=optimization.status;
    return false;
  }
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);
  object.fold=value;object.private_budget=output;object.kind=object_kind::rs_fold;object.load_number=0;
  result={slot,object.generation,this};report.result=result;report.published=true;return true;
}

void workspace::reclaim_rs_budgets() noexcept {
  auto** link=&rs_budgets_;
  while(*link){
    auto* holder=*link;
    if(holder->budget.current()){link=&holder->next;continue;}
    *link=holder->next;holder->~rs_budget_holder();memory_->deallocate(holder);
  }
}

bool workspace::lookup_rs_fold(const char* name,rs_fold_handle& result,error& err) const noexcept {
  if(!valid_fold_name(name))return fail(err,errc::malformed,0,"invalid RS fold name (identifier, at most 63 bytes)");
  for(uint32_t i=0;i<16;++i)if(objects_[i].occupied()&&!strcmp(objects_[i].name,name)){
    if(!objects_[i].fold)return fail(err,errc::unsupported,0,"workspace object is a graph, not an RS fold");
    result={i,objects_[i].generation,this};return true;
  }
  return fail(err,errc::invalid_graph,0,"unknown workspace RS fold");
}
const rs_fold* workspace::rs_fold_view(rs_fold_handle handle,error& err) const noexcept {
  if(handle.owner!=this||handle.slot>=16||objects_[handle.slot].generation!=handle.generation||!objects_[handle.slot].occupied()){
    fail(err,errc::invalid_graph,0,"invalid, foreign or stale workspace RS fold handle");return nullptr;
  }
  if(!objects_[handle.slot].fold){fail(err,errc::unsupported,0,"graph cannot be borrowed as an RS fold");return nullptr;}
  return objects_[handle.slot].fold;
}
bool workspace::inspect_rs_fold(rs_fold_handle handle,rs_fold_metrics& report,error& err) const noexcept {
  const auto* value=rs_fold_view(handle,err);if(!value)return false;
  report=value->metrics();return true;
}
bool workspace::drop_rs_fold(rs_fold_handle handle,error& err) noexcept {
  if(!rs_fold_view(handle,err))return false;
  auto& object=objects_[handle.slot];
  object.fold->~rs_fold();memory_->deallocate(object.fold);object.fold=nullptr;
  object.private_budget=nullptr;
  object.name[0]=0;object.load_number=0;object.kind=object_kind::loaded_dag;
  object.generation=detail::next_graph_generation(object.generation);
  reclaim_rs_budgets();return true;
}
bool workspace::create_rs_fold(const char* destination,object_handle source_handle,rs_limits limits,
    rs_fold_handle& result,resident_rs_fold_report& report,error& err) noexcept {
  return create_rs_fold(destination,source_handle,rs_normalization::lexical_left_comb,limits,result,report,err);
}
bool workspace::create_rs_fold(const char* destination,object_handle source_handle,rs_normalization normalization,rs_limits limits,
    rs_fold_handle& result,resident_rs_fold_report& report,error& err) noexcept {
  report={};report.source=source_handle;report.preparation.normalization=normalization;timer elapsed{report.total_ns};
  if(normalization!=rs_normalization::lexical_left_comb&&normalization!=rs_normalization::input_order_left_comb){
    report.preparation.status=rs_status::unsupported;return fail(err,errc::unsupported,0,"RS fold normalization selector is unsupported");}
  reclaim_rs_budgets();
  if(limits.max_work>options_.max_node_site_work)limits.max_work=options_.max_node_site_work;
  uint32_t slot{};if(!graph_slot(destination,slot,err))return false;
  const auto* source=graph_view(source_handle,err);if(!source)return false;
  if(objects_[source_handle.slot].kind!=object_kind::loaded_dag){
    report.preparation.status=rs_status::unsupported;
    return fail(err,errc::unsupported,0,"RS fold creation requires directly loaded original raw observations");
  }
  if(!options_.output_bytes)return fail(err,errc::resource_limit,0,"RS fold needs a positive private output limit");
  if(!checked_add(reserved_bytes(),options_.output_bytes,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS fold output reservation overflows");
  if(!admission(options_.output_bytes,false,err))return false;
  memory_budget* output{};rs_fold* value{};
  const bool prepared=[&]() noexcept {
    auto* budget_allocation=memory_->allocate(sizeof(rs_budget_holder),err);if(!budget_allocation)return false;
    auto* holder=::new(budget_allocation) rs_budget_holder{options_.output_bytes,rs_budgets_};
    rs_budgets_=holder;output=&holder->budget;
    auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;
    value=::new(allocation) rs_fold{};report.attempted=true;
    if(options_.cancellation.stop_requested()){
      report.cancelled=true;report.preparation.status=rs_status::incomplete;
      return fail(err,errc::resource_limit,0,"RS fold creation cancelled at a synchronous boundary");
    }
    const load_options options{.memory=output,.storage=options_.storage,.workers=1,
      .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    if(!value->initialize(*source,options,normalization,limits,report.preparation,err))return false;
    if(options_.cancellation.stop_requested()){
      report.cancelled=true;report.preparation.status=rs_status::incomplete;
      return fail(err,errc::resource_limit,0,"RS fold creation cancelled before publication");
    }
    return true;
  }();
  if(output)report.output=budget_metrics(*output);
  if(!prepared){
    if(value){value->~rs_fold();memory_->deallocate(value);}
    reclaim_rs_budgets();
    report.output.current_bytes=0;return false;
  }
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);
  object.fold=value;object.private_budget=output;object.kind=object_kind::rs_fold;object.load_number=0;
  result={slot,object.generation,this};report.result=result;report.published=true;return true;
}
bool workspace::rs_score(rs_fold_handle handle,rs_limits limits,resident_rs_score_report& report,error& err) noexcept {
  report={};report.fold=handle;timer elapsed{report.total_ns};
  reclaim_rs_budgets();
  report.scoring.resolution=rs_resolution::canonical_left_comb;
  if(limits.max_work>options_.max_node_site_work)limits.max_work=options_.max_node_site_work;
  const auto* source=rs_fold_view(handle,err);if(!source)return false;
  report.normalization=source->metrics().normalization;
  if(!options_.score_bytes)return fail(err,errc::resource_limit,0,"RS fold scoring needs a positive query limit");
  if(!checked_add(reserved_bytes(),options_.score_bytes,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS fold query reservation overflows");
  if(!admission(options_.score_bytes,false,err))return false;
  memory_budget query{options_.score_bytes};
  const bool completed=[&]() noexcept {
    report.attempted=true;
    if(options_.cancellation.stop_requested()){
      report.cancelled=true;report.scoring.status=rs_status::incomplete;
      return fail(err,errc::resource_limit,0,"RS fold scoring cancelled at a synchronous boundary");
    }
    return source->score(limits,report.scoring,err,&query);
  }();
  report.score=budget_metrics(query);report.completed=completed;return completed;
}
bool workspace::share_rs_fold(const char* destination,rs_fold_handle source_handle,rs_fold_handle& result,
    resident_rs_share_report& report,error& err) noexcept {
  report={};report.source=source_handle;timer elapsed{report.total_ns};reclaim_rs_budgets();
  uint32_t slot{};if(!graph_slot(destination,slot,err))return false;
  const auto* source=rs_fold_view(source_handle,err);if(!source)return false;
  auto* backing=objects_[source_handle.slot].private_budget;
  if(!backing)return fail(err,errc::invalid_graph,0,"RS source has no backing budget holder");
  report.reserved_bytes=reserved_bytes();
  if(!admission(0,false,err))return false;
  rs_fold* value{};
  const bool shared=[&]() noexcept {
    if(options_.cancellation.stop_requested()){
      report.cancelled=true;return fail(err,errc::resource_limit,0,"RS share cancelled at a synchronous boundary");
    }
    auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;
    value=::new(allocation) rs_fold{};
    if(!value->share_from(*source,err))return false;
    report.shared=true;
    if(options_.cancellation.stop_requested()){
      report.cancelled=true;return fail(err,errc::resource_limit,0,"RS share cancelled before publication");
    }
    return true;
  }();
  if(!shared){
    if(value){value->~rs_fold();memory_->deallocate(value);}
    report.backing=budget_metrics(*backing);report.backing_references=source->reference_count();
    reclaim_rs_budgets();return false;
  }
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);
  object.fold=value;object.private_budget=backing;object.kind=object_kind::rs_fold;object.load_number=0;
  result={slot,object.generation,this};report.result=result;report.published=true;
  report.backing=budget_metrics(*backing);report.backing_references=value->reference_count();return true;
}
bool workspace::compatible_rs_folds(rs_fold_handle left_handle,rs_fold_handle right_handle,rs_limits limits,
    resident_rs_compat_report& report,error& err) noexcept {
  report={};report.left=left_handle;report.right=right_handle;timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(limits.max_work>options_.max_node_site_work)limits.max_work=options_.max_node_site_work;
  const auto* left=rs_fold_view(left_handle,err);if(!left)return false;
  const auto* right=rs_fold_view(right_handle,err);if(!right)return false;
  if(!options_.score_bytes)return fail(err,errc::resource_limit,0,"RS compatibility needs a positive query limit");
  if(!checked_add(reserved_bytes(),options_.score_bytes,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS compatibility reservation overflows");
  if(!admission(options_.score_bytes,false,err))return false;
  memory_budget query{options_.score_bytes};
  const bool completed=[&]() noexcept {
    report.attempted=true;
    if(options_.cancellation.stop_requested()){
      report.cancelled=true;report.comparison.status=rs_status::incomplete;
      return fail(err,errc::resource_limit,0,"RS compatibility cancelled at a synchronous boundary");
    }
    return left->compatible_with(*right,query,limits,report.comparison,err);
  }();
  report.score=budget_metrics(query);report.completed=completed;return completed;
}
bool workspace::union_rs_folds(const char* destination,rs_fold_handle left_handle,rs_fold_handle right_handle,
    rs_union_limits limits,rs_fold_handle& result,resident_rs_union_report& report,error& err) noexcept {
  report={};report.left=left_handle;report.right=right_handle;timer elapsed{report.total_ns};
  reclaim_rs_budgets();
  if(limits.work.max_work>options_.max_node_site_work)limits.work.max_work=options_.max_node_site_work;
  uint32_t slot{};if(!graph_slot(destination,slot,err))return false;
  const auto* left=rs_fold_view(left_handle,err);if(!left)return false;
  const auto* right=rs_fold_view(right_handle,err);if(!right)return false;
  auto* left_budget=objects_[left_handle.slot].private_budget;
  auto* right_budget=objects_[right_handle.slot].private_budget;
  if(!left_budget||!right_budget)
    return fail(err,errc::invalid_graph,0,"RS union sources need backing budget holders");
  // Compatibility still runs for these candidates. Its successful fast path
  // alone may omit a new output budget and retain the existing left backing.
  const bool same_backing=left->shares_backing(*right);
  const bool fast_candidate=same_backing||
    (left->observations().leaf_count()==1&&right->observations().leaf_count()==1);
  const uint64_t query_bytes=same_backing?0:options_.score_bytes;
  if(!same_backing&&!query_bytes)return fail(err,errc::resource_limit,0,"RS union needs a positive query limit");
  if(!fast_candidate&&!options_.output_bytes)
    return fail(err,errc::resource_limit,0,"RS union needs a positive private output limit");
  uint64_t extra=query_bytes;
  if(!fast_candidate&&!checked_add(extra,options_.output_bytes,extra))
    return fail(err,errc::overflow,0,"RS union output/query reservation overflows");
  if(!checked_add(reserved_bytes(),extra,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS union aggregate reservation overflows");
  if(!admission(extra,false,err))return false;
  memory_budget query{query_bytes};memory_budget* output{};rs_fold* value{};
  const bool prepared=[&]() noexcept {
    if(!fast_candidate){
      auto* allocation=memory_->allocate(sizeof(rs_budget_holder),err);if(!allocation)return false;
      auto* holder=::new(allocation) rs_budget_holder{options_.output_bytes,rs_budgets_};
      rs_budgets_=holder;output=&holder->budget;
    }
    auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;
    value=::new(allocation) rs_fold{};report.attempted=true;
    if(options_.cancellation.stop_requested()){
      report.cancelled=true;report.preparation.status=rs_status::incomplete;
      return fail(err,errc::resource_limit,0,"RS union cancelled at a synchronous boundary");
    }
    const load_options options{.memory=output,.storage=options_.storage,.workers=1,
      .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    if(!value->union_from(*left,*right,options,query,limits,report.preparation,err))return false;
    if(options_.cancellation.stop_requested()){
      report.cancelled=true;report.preparation.status=rs_status::incomplete;
      return fail(err,errc::resource_limit,0,"RS union cancelled before publication");
    }
    return true;
  }();
  report.query=budget_metrics(query);
  if(output)report.output=budget_metrics(*output);
  if(!prepared){
    if(value){value->~rs_fold();memory_->deallocate(value);}
    reclaim_rs_budgets();report.output.current_bytes=0;return false;
  }
  memory_budget* retained=value->shares_backing(*left)?left_budget:output;
  if(!retained){
    value->~rs_fold();memory_->deallocate(value);reclaim_rs_budgets();
    report.output.current_bytes=0;
    return fail(err,errc::invalid_graph,0,"RS union produced no owned backing budget");
  }
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);
  object.fold=value;object.private_budget=retained;object.kind=object_kind::rs_fold;object.load_number=0;
  result={slot,object.generation,this};report.result=result;report.published=true;
  // An unused provisional output holder is never a published reservation.
  if(retained!=output){
    reclaim_rs_budgets();report.output={};
    if(!checked_add(reserved_bytes(),query_bytes,report.reserved_bytes))
      report.reserved_bytes=__UINT64_MAX__;
  }
  return true;
}
bool workspace::create_rs_part_display(const char* destination,rs_fold_handle carrier_handle,uint64_t part_leaves,
    rs_fold_handle source0_handle,rs_fold_handle source1_handle,uint64_t left,uint64_t right,rs_part_family_limits limits,
    rs_fold_handle& result,resident_rs_part_display_report& report,error& err) noexcept {
  return create_rs_part_display_selected(destination,carrier_handle,part_leaves,nullptr,source0_handle,source1_handle,
    left,right,limits,result,report,err);
}
bool workspace::create_rs_part_display(const char* destination,rs_fold_handle carrier_handle,rs_part_anchor_selector selector,
    rs_fold_handle source0_handle,rs_fold_handle source1_handle,uint64_t left,uint64_t right,rs_part_family_limits limits,
    rs_fold_handle& result,resident_rs_part_display_report& report,error& err) noexcept {
  return create_rs_part_display_selected(destination,carrier_handle,selector.leaves,&selector.descendant,source0_handle,source1_handle,
    left,right,limits,result,report,err);
}
bool workspace::create_rs_part_display_selected(const char* destination,rs_fold_handle carrier_handle,uint64_t part_leaves,
    const byte_view* descendant,rs_fold_handle source0_handle,rs_fold_handle source1_handle,uint64_t left,uint64_t right,rs_part_family_limits limits,
    rs_fold_handle& result,resident_rs_part_display_report& report,error& err) noexcept {
  report={};report.carrier=carrier_handle;report.sources[0]=source0_handle;report.sources[1]=source1_handle;report.part_leaves=part_leaves;
  timer elapsed{report.total_ns};reclaim_rs_budgets();
  auto& kernel=limits.kernel;
  if(kernel.work.max_work>options_.max_node_site_work)kernel.work.max_work=options_.max_node_site_work;
  if(kernel.max_classes>options_.max_active_sites)kernel.max_classes=options_.max_active_sites;
  if(kernel.tile_classes>options_.tile_sites)kernel.tile_classes=options_.tile_sites;
  report.max_work=kernel.work.max_work;report.max_classes=kernel.max_classes;report.tile_classes=kernel.tile_classes;
  uint32_t slot{};if(!graph_slot(destination,slot,err))return false;
  const auto* carrier=rs_fold_view(carrier_handle,err);if(!carrier)return false;
  const rs_fold* sources[2]{rs_fold_view(source0_handle,err),nullptr};if(!sources[0])return false;
  sources[1]=rs_fold_view(source1_handle,err);if(!sources[1])return false;
  if(!part_leaves||carrier->metrics().root_union)return fail(err,errc::unsupported,part_leaves,"RS part display requires a positive proper-clade size and fixed carrier");
  ogi::stop_source cancellation{};
  const auto request_stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{kernel.cancellation,request_stop};ogi::stop_callback workspace_stop{options_.cancellation,request_stop};
  kernel.cancellation=cancellation.get_token();report.attempted=true;
  if(!select_part_anchor(*carrier,part_leaves,descendant,kernel,report.anchor_cut,report.work,report.selector_work,report.cancelled,false,err))return false;
  if(!options_.controller_bytes||!options_.output_bytes||!options_.score_bytes)
    return fail(err,errc::resource_limit,0,"RS part display needs positive family/output/query budgets");
  uint64_t extra{};
  if(!checked_add(options_.controller_bytes,options_.output_bytes,extra)||!checked_add(extra,options_.score_bytes,extra)||
     !checked_add(reserved_bytes(),extra,report.reserved_bytes))return fail(err,errc::overflow,0,"RS part display reservations overflow");
  if(!admission(extra,false,err))return false;
  memory_budget family_memory{options_.controller_bytes},query{options_.score_bytes};memory_budget* output{};rs_fold* value{};
  const bool prepared=[&]() noexcept {
    auto* budget_allocation=memory_->allocate(sizeof(rs_budget_holder),err);if(!budget_allocation)return false;
    auto* holder=::new(budget_allocation) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=holder;output=&holder->budget;
    auto* allocation=memory_->allocate(sizeof(rs_fold),err);
    if(!allocation)return false;
    value=::new(allocation) rs_fold{};
    rs_part_family family{};auto construction=limits;construction.kernel.work.max_work=kernel.work.max_work-report.work;
    const bool built=family.initialize(*carrier,report.anchor_cut,sources,2,family_memory,query,construction,report.family_preparation,err);
    if(!checked_add(report.work,report.family_preparation.work,report.work))return fail(err,errc::overflow,0,"RS part command work overflows");
    if(report.work>kernel.work.max_work)return fail(err,errc::overflow,0,"RS part construction exceeded the command work cap");
    if(!built)return false;
    auto scoring=kernel;scoring.work.max_work=kernel.work.max_work-report.work;
    const load_options out{.memory=output,.storage=options_.storage,.workers=1,.max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    const bool displayed=family.materialize_display(left,right,*value,out,query,scoring,report.display,err);
    if(!checked_add(report.work,report.display.work,report.work))return fail(err,errc::overflow,0,"RS part command work overflows");
    if(report.work>kernel.work.max_work)return fail(err,errc::overflow,0,"RS part display exceeded the command work cap");
    if(!displayed)return false;
    if(cancellation.stop_requested())return fail(err,errc::resource_limit,report.work,"RS part display cancelled before publication");
    return true;
  }();
  report.family=budget_metrics(family_memory);report.query=budget_metrics(query);if(output)report.output=budget_metrics(*output);
  report.cancelled=report.cancelled||cancellation.stop_requested()||report.family_preparation.cancelled||report.display.cancelled;
  if(!prepared){
    if(value){value->~rs_fold();memory_->deallocate(value);}
    reclaim_rs_budgets();report.output.current_bytes=0;
    report.display.completed=report.display.materialized=report.display.verified=false;
    report.display.contextual_total=report.display.score=report.display.ua_score=0;report.display.verification.completed=false;
    report.display.verification.score=report.display.verification.ua_score=0;
    if(err.code==errc::resource_limit){report.display.status=rs_status::incomplete;report.display.cancelled=report.cancelled;}
    if(report.display.verification.prepared)report.display.verification.status=report.display.status;
    return false;
  }
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);
  object.fold=value;object.private_budget=output;object.kind=object_kind::rs_fold;object.load_number=0;
  result={slot,object.generation,this};report.result=result;report.published=true;return true;
}

bool workspace::create_rs_part_joint(const char* destination,rs_fold_handle carrier_handle,uint64_t part_leaves,
    rs_fold_handle source0_handle,rs_fold_handle source1_handle,rs_part_family_limits family_limits,rs_part_joint_limits limits,
    rs_fold_handle& result,resident_rs_part_joint_report& report,error& err) noexcept {
  const rs_fold_handle sources[]{source0_handle,source1_handle};
  return create_rs_part_joint(destination,carrier_handle,part_leaves,sources,2,family_limits,limits,result,report,err);
}
bool workspace::create_rs_part_joint(const char* destination,rs_fold_handle carrier_handle,rs_part_anchor_selector selector,
    rs_fold_handle source0_handle,rs_fold_handle source1_handle,rs_part_family_limits family_limits,rs_part_joint_limits limits,
    rs_fold_handle& result,resident_rs_part_joint_report& report,error& err) noexcept {
  const rs_fold_handle sources[]{source0_handle,source1_handle};
  return create_rs_part_joint(destination,carrier_handle,selector,sources,2,family_limits,limits,result,report,err);
}
bool workspace::create_rs_part_joint(const char* destination,rs_fold_handle carrier_handle,uint64_t part_leaves,
    const rs_fold_handle* source_handles,size_t source_count,rs_part_family_limits family_limits,rs_part_joint_limits limits,
    rs_fold_handle& result,resident_rs_part_joint_report& report,error& err) noexcept {
  return create_rs_part_joint_selected(destination,carrier_handle,part_leaves,nullptr,source_handles,source_count,
    family_limits,limits,result,report,err);
}
bool workspace::create_rs_part_joint(const char* destination,rs_fold_handle carrier_handle,rs_part_anchor_selector selector,
    const rs_fold_handle* source_handles,size_t source_count,rs_part_family_limits family_limits,rs_part_joint_limits limits,
    rs_fold_handle& result,resident_rs_part_joint_report& report,error& err) noexcept {
  return create_rs_part_joint_selected(destination,carrier_handle,selector.leaves,&selector.descendant,source_handles,source_count,
    family_limits,limits,result,report,err);
}
bool workspace::create_rs_part_joint_selected(const char* destination,rs_fold_handle carrier_handle,uint64_t part_leaves,
    const byte_view* descendant,const rs_fold_handle* source_handles,size_t source_count,rs_part_family_limits family_limits,rs_part_joint_limits limits,
    rs_fold_handle& result,resident_rs_part_joint_report& report,error& err) noexcept {
  const bool valid_sources=source_handles&&(source_count==2||source_count==3);
  rs_fold_handle source_copy[3]{};
  if(valid_sources)for(size_t i=0;i<source_count;++i)source_copy[i]=source_handles[i];
  report={};report.carrier=carrier_handle;report.source_count=source_count;report.part_leaves=part_leaves;
  if(!valid_sources){
    report.optimization.status=rs_status::invalid;
    return fail(err,errc::invalid_graph,source_count,"RS part joint requires exactly two or three donor handles");
  }
  for(size_t i=0;i<source_count;++i)report.sources[i]=source_copy[i];
  report.optimization.cache_requested=limits.cache_right;
  report.optimization.bound_early_cut_requested=limits.bound_early_cut;
  timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(limits.cache_right&&!limits.bnb){
    report.optimization.status=rs_status::invalid;
    return fail(err,errc::invalid_graph,0,"RS part RIGHT cache requires BnB");
  }
  if(limits.bound_early_cut&&(!limits.bnb||!limits.cache_right)){
    report.optimization.status=rs_status::invalid;
    return fail(err,errc::invalid_graph,0,"RS part early bound cutoff requires cached BnB");
  }
  auto& kernel=limits.kernel;
  if(kernel.work.max_work>options_.max_node_site_work)kernel.work.max_work=options_.max_node_site_work;
  if(kernel.max_classes>options_.max_active_sites)kernel.max_classes=options_.max_active_sites;
  if(kernel.tile_classes>options_.tile_sites)kernel.tile_classes=options_.tile_sites;
  report.max_work=kernel.work.max_work;report.max_classes=kernel.max_classes;report.tile_classes=kernel.tile_classes;
  uint32_t slot{};if(!graph_slot(destination,slot,err))return false;
  const auto* carrier=rs_fold_view(carrier_handle,err);if(!carrier)return false;
  const rs_fold* sources[3]{};
  for(size_t i=0;i<source_count;++i){sources[i]=rs_fold_view(source_copy[i],err);if(!sources[i])return false;}
  if(!part_leaves||carrier->metrics().root_union)return fail(err,errc::unsupported,part_leaves,"RS part joint requires a positive proper-clade size and fixed carrier");
  ogi::stop_source cancellation{};
  const auto request_stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{kernel.cancellation,request_stop};ogi::stop_callback workspace_stop{options_.cancellation,request_stop};
  kernel.cancellation=cancellation.get_token();report.attempted=true;
  if(!select_part_anchor(*carrier,part_leaves,descendant,kernel,report.anchor_cut,report.work,report.selector_work,report.cancelled,true,err))return false;
  if(!options_.controller_bytes||!options_.output_bytes||!options_.score_bytes)
    return fail(err,errc::resource_limit,0,"RS part joint needs positive family/output/query budgets");
  uint64_t extra{};
  if(!checked_add(options_.controller_bytes,options_.output_bytes,extra)||!checked_add(extra,options_.score_bytes,extra)||
     !checked_add(reserved_bytes(),extra,report.reserved_bytes))return fail(err,errc::overflow,0,"RS part joint reservations overflow");
  if(!admission(extra,false,err))return false;
  memory_budget family_memory{options_.controller_bytes},query{options_.score_bytes};memory_budget* output{};rs_fold* value{};
  const bool prepared=[&]() noexcept {
    auto* budget_allocation=memory_->allocate(sizeof(rs_budget_holder),err);if(!budget_allocation)return false;
    auto* holder=::new(budget_allocation) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=holder;output=&holder->budget;
    auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;
    value=::new(allocation) rs_fold{};
    rs_part_family family{};family_limits.kernel=kernel;family_limits.kernel.work.max_work=kernel.work.max_work-report.work;
    const bool built=family.initialize(*carrier,report.anchor_cut,sources,source_count,family_memory,query,family_limits,report.family_preparation,err);
    if(!checked_add(report.work,report.family_preparation.work,report.work))return fail(err,errc::overflow,0,"RS part joint command work overflows");
    if(report.work>kernel.work.max_work)return fail(err,errc::overflow,0,"RS part joint construction exceeded command work cap");
    if(!built)return false;
    limits.kernel.work.max_work=kernel.work.max_work-report.work;
    const load_options out{.memory=output,.storage=options_.storage,.workers=1,.max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    const bool optimized=family.optimize(*value,out,query,limits,report.optimization,err);
    if(!checked_add(report.work,report.optimization.work,report.work))return fail(err,errc::overflow,0,"RS part joint command work overflows");
    if(report.work>report.max_work)return fail(err,errc::overflow,0,"RS part joint exceeded command work cap");
    if(!optimized)return false;
    if(cancellation.stop_requested())return fail(err,errc::resource_limit,report.work,"RS part joint cancelled before publication");
    return true;
  }();
  report.family=budget_metrics(family_memory);report.query=budget_metrics(query);if(output)report.output=budget_metrics(*output);
  report.cancelled=report.cancelled||cancellation.stop_requested()||report.family_preparation.cancelled||report.optimization.cancelled;
  if(!prepared){
    if(value){value->~rs_fold();memory_->deallocate(value);}
    reclaim_rs_budgets();report.output.current_bytes=0;auto& optimization=report.optimization;
    optimization.completed=optimization.optimal=optimization.verified=optimization.selected_identity=optimization.improved=false;
    optimization.baseline_total=optimization.score=optimization.ua_score=0;optimization.selected_derivation=__UINT64_MAX__;
    optimization.choices[0]=optimization.choices[1]=0;
    optimization.identity_verification.completed=false;optimization.identity_verification.score=optimization.identity_verification.ua_score=0;
    auto& display=optimization.final_display;display.completed=display.materialized=display.verified=false;
    display.contextual_total=display.score=display.ua_score=0;display.verification.completed=false;
    display.verification.score=display.verification.ua_score=0;
    if(err.code==errc::resource_limit){optimization.status=rs_status::incomplete;optimization.cancelled=report.cancelled;}
    if(optimization.identity_verification.prepared)optimization.identity_verification.status=optimization.status;
    display.status=optimization.status;
    if(display.verification.prepared)display.verification.status=optimization.status;
    return false;
  }
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);
  object.fold=value;object.private_budget=output;object.kind=object_kind::rs_fold;object.load_number=0;
  result={slot,object.generation,this};report.result=result;report.published=true;return true;
}

bool workspace::create_rs_spr_descent(const char* destination,rs_fold_handle source_handle,rs_spr_descent_limits limits,
    rs_fold_handle& result,resident_rs_spr_descent_report& report,error& err) noexcept {
  report={};report.source=source_handle;timer elapsed{report.total_ns};reclaim_rs_budgets();
  auto& sweep=limits.sweep;
  if(sweep.work.max_work>options_.max_node_site_work)sweep.work.max_work=options_.max_node_site_work;
  if(sweep.max_classes>options_.max_active_sites)sweep.max_classes=options_.max_active_sites;
  if(sweep.tile_classes>options_.tile_sites)sweep.tile_classes=options_.tile_sites;
  report.max_work=sweep.work.max_work;report.max_sweeps=limits.max_sweeps;report.max_classes=sweep.max_classes;
  report.tile_classes=sweep.tile_classes;report.max_cuts=sweep.max_cuts;report.max_moves=sweep.max_moves;
  report.reuse_inside=sweep.reuse_inside;report.cut_batch=sweep.cut_batch;
  uint32_t slot{};if(!graph_slot(destination,slot,err))return false;
  const auto* source=rs_fold_view(source_handle,err);if(!source)return false;
  auto* source_budget=objects_[source_handle.slot].private_budget;
  if(!source_budget)return fail(err,errc::invalid_graph,0,"RS descent source has no backing budget holder");
  if(!options_.output_bytes||!options_.score_bytes)return fail(err,errc::resource_limit,0,"RS descent needs positive output/query limits");
  uint64_t outputs{},extra{};
  if(!checked_mul(options_.output_bytes,2,outputs)||!checked_add(outputs,options_.score_bytes,extra)||
     !checked_add(reserved_bytes(),extra,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS descent two-output/query reservation overflows");
  if(!admission(extra,false,err))return false;
  memory_budget query{options_.score_bytes};memory_budget* primary{};memory_budget* alternate{};rs_fold* value{};
  ogi::stop_source cancellation{};
  const auto request_stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{sweep.cancellation,request_stop};
  ogi::stop_callback workspace_stop{options_.cancellation,request_stop};sweep.cancellation=cancellation.get_token();
  const bool published=[&]() noexcept {
    report.attempted=true;
    auto* first_allocation=memory_->allocate(sizeof(rs_budget_holder),err);if(!first_allocation)return false;
    auto* first=::new(first_allocation) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=first;primary=&first->budget;
    auto* second_allocation=memory_->allocate(sizeof(rs_budget_holder),err);if(!second_allocation)return false;
    auto* second=::new(second_allocation) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=second;alternate=&second->budget;
    auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;
    value=::new(allocation) rs_fold{};
    const load_options output{.memory=primary,.storage=options_.storage,.workers=1,.max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    const auto outcome=value->spr_descent_from(*source,output,*alternate,query,limits,report.descent,err);
    if(outcome==rs_spr_descent_outcome::unavailable)return false;
    // A late stop preserves the verified carrier; it never revokes a useful
    // retained publication or silently certifies a cancelled plateau.
    if(cancellation.stop_requested()){
      report.descent.outcome=rs_spr_descent_outcome::retained_incomplete;report.descent.status=rs_status::incomplete;
      report.descent.stop=rs_spr_descent_stop::cancelled;report.descent.cancelled=true;
      report.descent.completed=report.descent.plateau=report.descent.no_eligible=false;
      report.descent.stop_error={errc::resource_limit,report.descent.sweeps_attempted,"RS descent cancelled before retained publication"};
    }
    return true;
  }();
  report.query=budget_metrics(query);if(primary)report.output=budget_metrics(*primary);if(alternate)report.alternate=budget_metrics(*alternate);
  report.cancelled=report.descent.cancelled;
  if(!published){
    if(value){value->~rs_fold();memory_->deallocate(value);}
    reclaim_rs_budgets();report.output.current_bytes=report.alternate.current_bytes=0;return false;
  }
  auto* actual=report.descent.retained_budget==1?primary:report.descent.retained_budget==2?alternate:source_budget;
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);
  object.fold=value;object.private_budget=actual;object.kind=object_kind::rs_fold;object.load_number=0;
  result={slot,object.generation,this};report.result=result;report.published=true;
  // Only empty losers retire. The published topology and direct original
  // observation backing keep their actual registered holders alive.
  reclaim_rs_budgets();return true;
}

bool workspace::create_rs_spr_swept(const char* destination,rs_fold_handle source_handle,rs_spr_limits limits,
    rs_fold_handle& result,resident_rs_spr_report& report,error& err) noexcept {
  report={};report.source=source_handle;timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(limits.work.max_work>options_.max_node_site_work)limits.work.max_work=options_.max_node_site_work;
  if(limits.max_classes>options_.max_active_sites)limits.max_classes=options_.max_active_sites;
  if(limits.tile_classes>options_.tile_sites)limits.tile_classes=options_.tile_sites;
  report.max_work=limits.work.max_work;report.max_classes=limits.max_classes;report.tile_classes=limits.tile_classes;
  report.max_cuts=limits.max_cuts;report.max_moves=limits.max_moves;
  uint32_t slot{};if(!graph_slot(destination,slot,err))return false;
  const auto* source=rs_fold_view(source_handle,err);if(!source)return false;
  if(!options_.output_bytes||!options_.score_bytes)
    return fail(err,errc::resource_limit,0,"RS SPR needs positive output and query limits");
  uint64_t extra{};
  if(!checked_add(options_.output_bytes,options_.score_bytes,extra)||!checked_add(reserved_bytes(),extra,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS SPR output/query reservation overflows");
  if(!admission(extra,false,err))return false;
  memory_budget query{options_.score_bytes};memory_budget* output{};rs_fold* value{};
  ogi::stop_source cancellation{};
  const auto request_stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,request_stop};
  ogi::stop_callback workspace_stop{options_.cancellation,request_stop};
  limits.cancellation=cancellation.get_token();
  const bool prepared=[&]() noexcept {
    report.attempted=true;
    if(cancellation.stop_requested()){
      report.sweep.status=rs_status::incomplete;report.sweep.cancelled=true;
      return fail(err,errc::resource_limit,0,"RS SPR cancelled before search");
    }
    auto* budget_allocation=memory_->allocate(sizeof(rs_budget_holder),err);if(!budget_allocation)return false;
    auto* holder=::new(budget_allocation) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=holder;output=&holder->budget;
    auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;
    value=::new(allocation) rs_fold{};
    const load_options options{.memory=output,.storage=options_.storage,.workers=1,.max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    if(!value->spr_sweep_from(*source,options,query,limits,report.sweep,err))return false;
    if(cancellation.stop_requested()){
      report.sweep.status=rs_status::incomplete;report.sweep.cancelled=true;
      return fail(err,errc::resource_limit,0,"RS SPR cancelled before publication");
    }
    return true;
  }();
  report.query=budget_metrics(query);if(output)report.output=budget_metrics(*output);
  report.cancelled=report.sweep.cancelled;
  if(!prepared){
    if(value){value->~rs_fold();memory_->deallocate(value);}
    reclaim_rs_budgets();report.output.current_bytes=0;
    report.sweep.completed=report.sweep.verified=report.sweep.improved=report.sweep.plateau=report.sweep.no_eligible=false;
    report.sweep.score=report.sweep.ua_score=0;report.sweep.selected_cut=report.sweep.selected_target=__UINT64_MAX__;
    report.sweep.verification.completed=false;report.sweep.verification.score=report.sweep.verification.ua_score=0;
    if(report.sweep.verification.prepared)report.sweep.verification.status=report.sweep.status;
    return false;
  }
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);
  object.fold=value;object.private_budget=output;object.kind=object_kind::rs_fold;object.load_number=0;
  result={slot,object.generation,this};report.result=result;report.published=true;return true;
}

bool workspace::create_rs_optimized(const char* destination,rs_fold_handle source_handle,rs_joint_limits limits,
    rs_fold_handle& result,resident_rs_optimize_report& report,error& err) noexcept {
  report={};report.source=source_handle;timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(limits.work.max_work>options_.max_node_site_work)limits.work.max_work=options_.max_node_site_work;
  if(limits.max_classes>options_.max_active_sites)limits.max_classes=options_.max_active_sites;
  if(limits.tile_classes>options_.tile_sites)limits.tile_classes=options_.tile_sites;
  report.max_work=limits.work.max_work;report.max_classes=limits.max_classes;
  report.tile_classes=limits.tile_classes;report.max_derivations=limits.max_derivations;
  uint32_t slot{};if(!graph_slot(destination,slot,err))return false;
  const auto* source=rs_fold_view(source_handle,err);if(!source)return false;
  if(!options_.output_bytes||!options_.score_bytes)
    return fail(err,errc::resource_limit,0,"RS optimization needs positive output and query limits");
  uint64_t extra{};
  if(!checked_add(options_.output_bytes,options_.score_bytes,extra)||
     !checked_add(reserved_bytes(),extra,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS optimization output/query reservation overflows");
  if(!admission(extra,false,err))return false;
  memory_budget query{options_.score_bytes};memory_budget* output{};rs_fold* value{};
  ogi::stop_source cancellation{};
  const auto request_stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,request_stop};
  ogi::stop_callback workspace_stop{options_.cancellation,request_stop};
  limits.cancellation=cancellation.get_token();
  const bool prepared=[&]() noexcept {
    report.attempted=true;
    if(cancellation.stop_requested()){
      report.optimization.status=rs_status::incomplete;report.optimization.cancelled=true;
      return fail(err,errc::resource_limit,0,"RS optimization cancelled at a synchronous boundary");
    }
    auto* budget_allocation=memory_->allocate(sizeof(rs_budget_holder),err);if(!budget_allocation)return false;
    auto* holder=::new(budget_allocation) rs_budget_holder{options_.output_bytes,rs_budgets_};
    rs_budgets_=holder;output=&holder->budget;
    auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;
    value=::new(allocation) rs_fold{};
    const load_options options{.memory=output,.storage=options_.storage,.workers=1,
      .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    if(!value->optimize_root_from(*source,options,query,limits,report.optimization,err))return false;
    if(cancellation.stop_requested()){
      report.optimization.status=rs_status::incomplete;report.optimization.cancelled=true;
      return fail(err,errc::resource_limit,0,"RS optimization cancelled before publication");
    }
    return true;
  }();
  report.query=budget_metrics(query);if(output)report.output=budget_metrics(*output);
  report.cancelled=report.optimization.cancelled;
  if(!prepared){
    if(value){value->~rs_fold();memory_->deallocate(value);}
    reclaim_rs_budgets();report.output.current_bytes=0;
    report.optimization.prepared=false;report.optimization.completed=false;
    report.optimization.optimal=false;report.optimization.verified=false;
    report.optimization.score=0;report.optimization.ua_score=0;
    report.optimization.selected_partition=__UINT64_MAX__;report.optimization.selected_derivation=__UINT64_MAX__;
    report.optimization.selected_slots=0;report.optimization.verification.completed=false;
    report.optimization.verification.score=0;report.optimization.verification.ua_score=0;
    return false;
  }
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);
  object.fold=value;object.private_budget=output;object.kind=object_kind::rs_fold;object.load_number=0;
  result={slot,object.generation,this};report.result=result;report.published=true;return true;
}
bool workspace::create_rs_context_optimized(const char* destination,rs_fold_handle carrier_handle,uint64_t cut,
    rs_fold_handle grammar_handle,uint64_t root_partition,uint64_t root_slot,rs_joint_limits limits,
    rs_fold_handle& result,resident_rs_context_optimize_report& report,error& err) noexcept {
  report={};report.carrier=carrier_handle;report.grammar=grammar_handle;
  report.cut=cut;report.root_partition=root_partition;report.root_slot=root_slot;
  timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(limits.work.max_work>options_.max_node_site_work)limits.work.max_work=options_.max_node_site_work;
  if(limits.max_classes>options_.max_active_sites)limits.max_classes=options_.max_active_sites;
  if(limits.tile_classes>options_.tile_sites)limits.tile_classes=options_.tile_sites;
  report.max_work=limits.work.max_work;report.max_classes=limits.max_classes;
  report.tile_classes=limits.tile_classes;report.max_derivations=limits.max_derivations;
  uint32_t slot{};if(!graph_slot(destination,slot,err))return false;
  const auto* carrier=rs_fold_view(carrier_handle,err);if(!carrier)return false;
  const auto* grammar=rs_fold_view(grammar_handle,err);if(!grammar)return false;
  if(!options_.output_bytes||!options_.score_bytes)
    return fail(err,errc::resource_limit,0,"RS contextual optimization needs positive output and query limits");
  uint64_t extra{};
  if(!checked_mul(options_.output_bytes,2,extra)||!checked_add(extra,options_.score_bytes,extra)||
     !checked_add(reserved_bytes(),extra,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS contextual optimization reservation overflows");
  if(!admission(extra,false,err))return false;
  memory_budget context_output{options_.output_bytes},query{options_.score_bytes};
  memory_budget* output{};rs_fold* value{};ogi::stop_source cancellation{};
  const auto request_stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,request_stop};
  ogi::stop_callback workspace_stop{options_.cancellation,request_stop};
  limits.cancellation=cancellation.get_token();
  bool prepared=[&]() noexcept {
    report.attempted=true;
    if(cancellation.stop_requested()){
      report.preparation.status=rs_status::incomplete;report.preparation.cancelled=true;
      return fail(err,errc::resource_limit,0,"RS contextual optimization cancelled at a synchronous boundary");
    }
    ::ogi_phylo::rs_context response{};
    const rs_context_limits preparation_limits{.work=limits.work,.max_classes=limits.max_classes,
      .tile_classes=limits.tile_classes,.cancellation=limits.cancellation};
    if(!response.initialize(*carrier,cut,context_output,query,preparation_limits,report.preparation,err))return false;
    if(report.preparation.work>limits.work.max_work)
      return fail(err,errc::resource_limit,report.preparation.work,"RS context preparation exhausted the command work limit");
    auto* budget_allocation=memory_->allocate(sizeof(rs_budget_holder),err);if(!budget_allocation)return false;
    auto* holder=::new(budget_allocation) rs_budget_holder{options_.output_bytes,rs_budgets_};
    rs_budgets_=holder;output=&holder->budget;
    auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;
    value=::new(allocation) rs_fold{};
    const load_options options{.memory=output,.storage=options_.storage,.workers=1,
      .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    auto analysis_limits=limits;analysis_limits.work.max_work-=report.preparation.work;
    if(!response.optimize_candidate_slot(*grammar,root_partition,root_slot,*value,options,query,
        analysis_limits,report.optimization,err))return false;
    if(cancellation.stop_requested()){
      report.optimization.status=rs_status::incomplete;report.optimization.cancelled=true;
      return fail(err,errc::resource_limit,0,"RS contextual optimization cancelled before publication");
    }
    return true;
  }();
  if(!checked_add(report.preparation.work,report.optimization.work,report.work)){
    prepared=false;report.optimization.status=rs_status::invalid;
    fail(err,errc::overflow,0,"RS contextual optimization work counter overflows");
  }
  report.context_output=budget_metrics(context_output);report.query=budget_metrics(query);
  if(output)report.output=budget_metrics(*output);
  report.cancelled=report.preparation.cancelled||report.optimization.cancelled;
  if(!prepared){
    if(value){value->~rs_fold();memory_->deallocate(value);}
    reclaim_rs_budgets();report.output.current_bytes=0;
    report.preparation.prepared=false;report.preparation.baseline_total=0;
    report.preparation.baseline_ua=0;report.preparation.identity_total=0;
    report.optimization.prepared=false;report.optimization.completed=false;
    report.optimization.optimal=false;report.optimization.verified=false;
    report.optimization.selected_identity=false;report.optimization.improved=false;
    report.optimization.selected_candidate=__UINT64_MAX__;
    report.optimization.baseline_total=0;report.optimization.score=0;report.optimization.ua_score=0;
    report.optimization.verification.completed=false;
    report.optimization.verification.score=0;report.optimization.verification.ua_score=0;
    if(report.optimization.verification.prepared)report.optimization.verification.status=report.optimization.status;
    return false;
  }
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);
  object.fold=value;object.private_budget=output;object.kind=object_kind::rs_fold;object.load_number=0;
  result={slot,object.generation,this};report.result=result;report.published=true;return true;
}
bool workspace::rs_checkpoint(rs_fold_handle handle,const char* path,rs_checkpoint_limits limits,
    resident_rs_checkpoint_report& report,error& err) noexcept {
  report={};report.source=handle;timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(limits.work.max_work>options_.max_node_site_work)limits.work.max_work=options_.max_node_site_work;
  if(limits.max_output_bytes>options_.input.max_input_bytes)limits.max_output_bytes=options_.input.max_input_bytes;
  if(limits.max_nodes>options_.max_nodes)limits.max_nodes=options_.max_nodes;
  if(limits.max_edges>options_.max_edges)limits.max_edges=options_.max_edges;
  limits.storage=options_.storage;
  report.max_work=limits.work.max_work;report.max_output_bytes=limits.max_output_bytes;
  report.max_record_bytes=limits.max_record_bytes;report.max_nodes=limits.max_nodes;report.max_edges=limits.max_edges;
  const auto* source=rs_fold_view(handle,err);if(!source)return false;
  if(!path||!*path||!strcmp(path,"-"))return fail(err,errc::malformed,0,"RS checkpoint requires a nonempty file path");
  size_t length{};while(length<4096&&path[length])++length;
  if(length==4096)return fail(err,errc::resource_limit,0,"RS checkpoint path exceeds4095 bytes");
  if(!options_.working_bytes||!options_.score_bytes)
    return fail(err,errc::resource_limit,0,"RS checkpoint needs positive reload and query limits");
  uint64_t extra{};
  if(!checked_mul(options_.working_bytes,2,extra)||!checked_add(extra,options_.score_bytes,extra)||
     !checked_add(extra,native_detail::writer_budget_bytes,extra)||
     !checked_add(reserved_bytes(),extra,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS checkpoint four-budget reservation overflows");
  if(!admission(extra,false,err))return false;
  memory_budget writer{native_detail::writer_budget_bytes},reload_graph{options_.working_bytes};
  memory_budget reload_fold{options_.working_bytes},query{options_.score_bytes};ogi::stop_source cancellation{};
  const auto request_stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,request_stop};
  ogi::stop_callback workspace_stop{options_.cancellation,request_stop};
  limits.cancellation=cancellation.get_token();report.attempted=true;
  const rs_checkpoint_budgets budgets{&writer,&reload_graph,&reload_fold,&query};
  const bool completed=source->checkpoint_native(path,budgets,limits,report.checkpoint,err);
  // A native link success is the commit point. Never withdraw a published
  // checkpoint merely because cancellation arrives after that operation.
  report.writer=budget_metrics(writer);report.reload_graph=budget_metrics(reload_graph);
  report.reload_fold=budget_metrics(reload_fold);report.query=budget_metrics(query);
  report.completed=completed;report.cancelled=report.checkpoint.cancelled;return completed;
}
bool workspace::rs_envelopes(rs_fold_handle handle,rs_envelope_limits limits,
    resident_rs_envelopes_report& report,error& err) noexcept {
  report={};report.source=handle;timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(limits.work.max_work>options_.max_node_site_work)limits.work.max_work=options_.max_node_site_work;
  if(limits.max_classes>options_.max_active_sites)limits.max_classes=options_.max_active_sites;
  if(limits.tile_classes>options_.tile_sites)limits.tile_classes=options_.tile_sites;
  limits.retain_rows=false;
  const auto* source=rs_fold_view(handle,err);if(!source)return false;
  if(!options_.score_bytes)return fail(err,errc::resource_limit,0,"RS envelopes need a positive query limit");
  if(!checked_add(reserved_bytes(),options_.score_bytes,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS envelope query reservation overflows");
  if(!admission(options_.score_bytes,false,err))return false;
  memory_budget query{options_.score_bytes};
  // These zero-allocation registrations forward stop requests, never rows.
  ogi::stop_source cancellation{};
  const auto request_stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,request_stop};
  ogi::stop_callback workspace_stop{options_.cancellation,request_stop};
  limits.cancellation=cancellation.get_token();
  const bool completed=[&]() noexcept {
    report.attempted=true;
    if(cancellation.stop_requested()){
      report.analysis.status=rs_status::incomplete;report.analysis.cancelled=true;
      return fail(err,errc::resource_limit,0,"RS envelope query cancelled at a synchronous boundary");
    }
    buffer<rs_envelope_row> rows{query,true};
    if(!source->envelopes(query,limits,rows,report.analysis,err))return false;
    if(cancellation.stop_requested()){
      report.analysis.status=rs_status::incomplete;report.analysis.completed=false;report.analysis.cancelled=true;
      report.analysis.relaxed_total=0;report.analysis.inside_relaxation=0;report.analysis.reference_closure_adjustment=0;
      return fail(err,errc::resource_limit,0,"RS envelope query cancelled before aggregate publication");
    }
    return true;
  }();
  if(!completed){
    report.analysis.completed=false;report.analysis.relaxed_total=0;
    report.analysis.inside_relaxation=0;report.analysis.reference_closure_adjustment=0;
  }
  report.query=budget_metrics(query);report.completed=completed;report.cancelled=report.analysis.cancelled;
  return completed;
}
bool workspace::rs_context(rs_fold_handle handle,uint64_t cut,rs_context_limits limits,
    resident_rs_context_report& report,error& err) noexcept {
  report={};report.source=handle;report.cut=cut;timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(limits.work.max_work>options_.max_node_site_work)limits.work.max_work=options_.max_node_site_work;
  if(limits.max_classes>options_.max_active_sites)limits.max_classes=options_.max_active_sites;
  if(limits.tile_classes>options_.tile_sites)limits.tile_classes=options_.tile_sites;
  const auto* source=rs_fold_view(handle,err);if(!source)return false;
  if(!options_.output_bytes||!options_.score_bytes)
    return fail(err,errc::resource_limit,0,"RS context needs positive output and query limits");
  uint64_t extra{};
  if(!checked_add(options_.output_bytes,options_.score_bytes,extra)||
     !checked_add(reserved_bytes(),extra,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS context output/query reservation overflows");
  if(!admission(extra,false,err))return false;
  memory_budget output{options_.output_bytes},query{options_.score_bytes};
  ogi::stop_source cancellation{};
  const auto request_stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,request_stop};
  ogi::stop_callback workspace_stop{options_.cancellation,request_stop};
  limits.cancellation=cancellation.get_token();
  const bool completed=[&]() noexcept {
    report.attempted=true;
    if(cancellation.stop_requested()){
      report.preparation.status=rs_status::incomplete;report.preparation.cancelled=true;
      return fail(err,errc::resource_limit,0,"RS context cancelled at a synchronous boundary");
    }
    ::ogi_phylo::rs_context response{};
    if(!response.initialize(*source,cut,output,query,limits,report.preparation,err))return false;
    if(cancellation.stop_requested()){
      report.preparation.status=rs_status::incomplete;report.preparation.cancelled=true;
      return fail(err,errc::resource_limit,0,"RS context cancelled before aggregate publication");
    }
    return true;
  }();
  if(!completed){
    report.preparation.prepared=false;report.preparation.baseline_total=0;
    report.preparation.baseline_ua=0;report.preparation.identity_total=0;
  }
  report.output=budget_metrics(output);report.query=budget_metrics(query);
  report.completed=completed;report.cancelled=report.preparation.cancelled;return completed;
}
bool workspace::rs_context_envelopes(rs_fold_handle carrier_handle,uint64_t cut,rs_fold_handle grammar_handle,
    uint64_t root_partition,uint64_t root_slot,rs_envelope_limits limits,
    resident_rs_context_envelopes_report& report,error& err) noexcept {
  report={};report.carrier=carrier_handle;report.grammar=grammar_handle;
  report.cut=cut;report.root_partition=root_partition;report.root_slot=root_slot;
  timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(limits.work.max_work>options_.max_node_site_work)limits.work.max_work=options_.max_node_site_work;
  if(limits.max_classes>options_.max_active_sites)limits.max_classes=options_.max_active_sites;
  if(limits.tile_classes>options_.tile_sites)limits.tile_classes=options_.tile_sites;
  limits.retain_rows=false;
  const auto* carrier=rs_fold_view(carrier_handle,err);if(!carrier)return false;
  const auto* grammar=rs_fold_view(grammar_handle,err);if(!grammar)return false;
  if(!options_.output_bytes||!options_.score_bytes)
    return fail(err,errc::resource_limit,0,"RS contextual envelopes need positive output and query limits");
  uint64_t extra{};
  if(!checked_add(options_.output_bytes,options_.score_bytes,extra)||
     !checked_add(reserved_bytes(),extra,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS contextual-envelope reservation overflows");
  if(!admission(extra,false,err))return false;
  memory_budget output{options_.output_bytes},query{options_.score_bytes};
  ogi::stop_source cancellation{};
  const auto request_stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,request_stop};
  ogi::stop_callback workspace_stop{options_.cancellation,request_stop};
  limits.cancellation=cancellation.get_token();
  bool completed=[&]() noexcept {
    report.attempted=true;
    if(cancellation.stop_requested()){
      report.preparation.status=rs_status::incomplete;report.preparation.cancelled=true;
      return fail(err,errc::resource_limit,0,"RS contextual envelopes cancelled at a synchronous boundary");
    }
    ::ogi_phylo::rs_context response{};
    const rs_context_limits preparation_limits{.work=limits.work,.max_classes=limits.max_classes,
      .tile_classes=limits.tile_classes,.cancellation=limits.cancellation};
    if(!response.initialize(*carrier,cut,output,query,preparation_limits,report.preparation,err))return false;
    if(report.preparation.work>limits.work.max_work){
      report.analysis.status=rs_status::incomplete;
      return fail(err,errc::resource_limit,report.preparation.work,"RS context preparation exhausted the command work limit");
    }
    auto analysis_limits=limits;analysis_limits.work.max_work-=report.preparation.work;
    buffer<rs_context_envelope_row> rows{query,true};
    if(!response.envelopes_candidate_slot(*grammar,root_partition,root_slot,query,analysis_limits,rows,report.analysis,err))return false;
    if(cancellation.stop_requested()){
      report.analysis.status=rs_status::incomplete;report.analysis.cancelled=true;
      return fail(err,errc::resource_limit,0,"RS contextual envelopes cancelled before aggregate publication");
    }
    return true;
  }();
  if(!checked_add(report.preparation.work,report.analysis.work,report.work)){
    completed=false;report.analysis.status=rs_status::invalid;
    fail(err,errc::overflow,0,"RS contextual-envelope work counter overflows");
  }
  if(!completed){
    report.preparation.prepared=false;report.preparation.baseline_total=0;
    report.preparation.baseline_ua=0;report.preparation.identity_total=0;
    report.analysis.completed=false;report.analysis.contextual_relaxation=0;
    report.analysis.inside_relaxation=0;report.analysis.context_adjustment=0;
  }
  report.output=budget_metrics(output);report.query=budget_metrics(query);
  report.completed=completed;report.cancelled=report.preparation.cancelled||report.analysis.cancelled;
  return completed;
}
} // namespace ogi_phylo::larch3
