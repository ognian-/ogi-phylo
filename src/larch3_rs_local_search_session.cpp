#include <ogi_phylo/larch3_workspace.hpp>
#include <sys/stat.h>
#include <string.h>

namespace ogi_phylo::larch3 {
namespace {
resident_sample_budget observe(memory_budget& value) noexcept {
  return {value.limit(),value.current(),value.peak(),value.scratch_peak(),value.allocation_count(),value.tracked_copy_bytes()};
}
bool total_roles(const workspace_options& options,uint64_t& result) noexcept {
  uint64_t outputs{},controllers{};
  return checked_mul(options.output_bytes,2,outputs)&&checked_mul(options.controller_bytes,2,controllers)&&
    checked_add(outputs,controllers,result)&&checked_add(result,options.working_bytes,result)&&
    checked_add(result,options.score_bytes,result);
}
bool session_name(const char* name) noexcept {
  if(!name||!*name||strlen(name)>63)return false;
  for(const auto* p=name;*p;++p)if(!((*p>='a'&&*p<='z')||(*p>='A'&&*p<='Z')||
      (*p>='0'&&*p<='9'&&p!=name)||*p=='_'))return false;
  return true;
}
}
struct workspace::rs_local_spr_session_owner {
  char name[64]{};rs_fold_handle source{};rs_conditional_chart_builder_handle builder{};
  rs_budget_holder* roles[6]{};
  rs_context_metrics initial_context{};rs_local_spr_preparation_metrics initial_preparation{};
  uint64_t initialization_work{};
  rs_local_spr_session value;
  rs_local_spr_session_budgets budgets() const noexcept {
    return {&roles[0]->budget,&roles[1]->budget,&roles[2]->budget,&roles[3]->budget,&roles[4]->budget};
  }
};
const char* workspace::rs_local_spr_session_name() const noexcept {
  return local_spr_session_?local_spr_session_->name:nullptr;
}
bool workspace::rs_local_spr_session_uses_budget(const memory_budget* value) const noexcept {
  if(local_spr_session_)for(const auto* role:local_spr_session_->roles)if(role&&&role->budget==value)return true;
  return false;
}
void workspace::clear_rs_local_spr_session() noexcept {
  if(local_spr_session_){local_spr_session_->~rs_local_spr_session_owner();memory_->deallocate(local_spr_session_);local_spr_session_=nullptr;}
  if(local_spr_session_generation_!=__UINT64_MAX__)++local_spr_session_generation_;
  reclaim_rs_budgets();
}
bool workspace::valid_rs_local_spr_session(rs_local_spr_session_handle handle,error& err) const noexcept {
  return (handle.owner==this&&local_spr_session_&&handle.generation==local_spr_session_generation_)||
    fail(err,errc::invalid_graph,0,"invalid, foreign or stale local SPR session handle");
}
bool workspace::lookup_rs_local_spr_session(const char* name,rs_local_spr_session_handle& result,error& err) const noexcept {
  if(!session_name(name))return fail(err,errc::malformed,0,"invalid local SPR session name");
  if(!local_spr_session_||strcmp(local_spr_session_->name,name))return fail(err,errc::invalid_graph,0,"unknown local SPR session");
  result={local_spr_session_generation_,this};return true;
}
bool workspace::describe_rs_local_spr_session(resident_rs_local_spr_session_report& result,error& err) const noexcept {
  resident_rs_local_spr_session_report observed{};auto& owner=*local_spr_session_;
  if(!owner.value.inspect(observed.progress,err))return false;
  observed.session={local_spr_session_generation_,this};observed.source=owner.source;observed.builder=owner.builder;
  observed.initial_context=owner.initial_context;observed.initial_preparation=owner.initial_preparation;
  observed.initialization_work=owner.initialization_work;
  observed.source_current=owner.source.owner==this&&owner.source.slot<16&&objects_[owner.source.slot].fold&&
    objects_[owner.source.slot].generation==owner.source.generation;
  observed.observations=observe(owner.roles[0]->budget);observed.context_owner=observe(owner.roles[1]->budget);
  observed.owner=observe(owner.roles[2]->budget);observed.scratch=observe(owner.roles[3]->budget);
  observed.control=observe(owner.roles[4]->budget);observed.output=observe(owner.roles[5]->budget);
  observed.reserved_bytes=reserved_bytes();result=observed;return true;
}
bool workspace::inspect_rs_local_spr_session(rs_local_spr_session_handle handle,
    resident_rs_local_spr_session_report& report,error& err) const noexcept {
  return valid_rs_local_spr_session(handle,err)&&describe_rs_local_spr_session(report,err);
}
bool workspace::initialize_rs_local_spr_session(const char* name,const rs_local_spr& problem,uint64_t seed,
    rs_local_spr_search_limits limits,rs_local_spr_session_handle& result,
    resident_rs_local_spr_session_report& report,error& err) noexcept {
  if(local_spr_session_)return fail(err,errc::invalid_graph,0,"local SPR session already exists; drop it before begin");
  if(local_spr_session_generation_==__UINT64_MAX__)return fail(err,errc::resource_limit,0,"local SPR session generation exhausted");
  uint32_t unused{};if(!graph_slot(name,unused,err,false))return false;
  uint64_t extra{};if(!total_roles(options_,extra))return fail(err,errc::overflow,0,"local SPR session reservation overflows");
  if(!options_.output_bytes||!options_.working_bytes||!options_.controller_bytes||!options_.score_bytes)
    return fail(err,errc::resource_limit,0,"local SPR session needs positive persistent provider roles");
  if(!admission(extra,false,err))return false;
  auto* allocation=memory_->allocate(sizeof(rs_local_spr_session_owner),err);if(!allocation)return false;
  auto* owner=::new(allocation) rs_local_spr_session_owner{};
  owner->source=report.source;owner->builder=report.builder;owner->initial_context=report.initial_context;
  owner->initial_preparation=report.initial_preparation;owner->initialization_work=report.initialization_work;
  memcpy(owner->name,name,strlen(name)+1);
  const uint64_t sizes[]{options_.output_bytes,options_.working_bytes,options_.controller_bytes,
    options_.score_bytes,options_.controller_bytes,options_.output_bytes};
  bool ready=true;
  for(size_t i=0;i<6;++i){
    auto* block=memory_->allocate(sizeof(rs_budget_holder),err);if(!block){ready=false;break;}
    auto* holder=::new(block) rs_budget_holder{sizes[i],rs_budgets_};rs_budgets_=holder;owner->roles[i]=holder;
  }
  if(ready){
    const load_options output{.memory=&owner->roles[5]->budget,.storage=options_.storage,.workers=1,
      .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    report.attempted=true;ready=owner->value.begin(problem,seed,owner->budgets(),output,limits,report.progress,err);
  }
  if(!ready){owner->~rs_local_spr_session_owner();memory_->deallocate(owner);reclaim_rs_budgets();return false;}
  local_spr_session_=owner;const auto progress=report.progress;
  if(!describe_rs_local_spr_session(report,err)){clear_rs_local_spr_session();return false;}
  report.progress=progress;report.attempted=report.published=true;result={local_spr_session_generation_,this};return true;
}
bool workspace::advance_rs_local_spr_session(rs_local_spr_session_handle handle,uint64_t quota,
    resident_rs_local_spr_session_report& report,error& err) noexcept {
  if(!valid_rs_local_spr_session(handle,err))return false;
  resident_rs_local_spr_session_report observed{};const auto started=clock_ns();
  const bool advanced=local_spr_session_->value.advance(quota,observed.progress,err,options_.cancellation);
  const auto cause=err;const auto progress=observed.progress;error ignored{};
  (void)describe_rs_local_spr_session(observed,ignored);observed.progress=progress;
  observed.attempted=quota!=0;observed.total_ns=clock_ns()-started;report=observed;err=cause;return advanced;
}
bool workspace::finish_rs_local_spr_session(const char* destination,rs_local_spr_session_handle handle,
    rs_fold_handle& result,resident_rs_local_spr_session_report& report,error& err) noexcept {
  if(!valid_rs_local_spr_session(handle,err))return false;
  uint32_t slot{};if(!graph_slot(destination,slot,err))return false;
  auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;
  auto* value=::new(allocation) rs_fold{};
  resident_rs_local_spr_session_report observed{};const auto started=clock_ns();bool finished{};
  {
    rs_local_spr_collection points{};
    finished=local_spr_session_->value.finish(points,observed.progress,err,options_.cancellation);
    if(finished){const auto* best=points.best_view(err);finished=best&&value->share_from(*best,err);}
  }
  memory_budget* backing{};if(finished){backing=rs_fold_backing_budget(*value,err);finished=backing!=nullptr;}
  const auto cause=err;const auto progress=observed.progress;error ignored{};
  (void)describe_rs_local_spr_session(observed,ignored);observed.progress=progress;observed.attempted=true;
  if(!finished){value->~rs_fold();memory_->deallocate(value);observed.total_ns=clock_ns()-started;report=observed;err=cause;return false;}
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);object.fold=value;
  object.private_budget=backing;object.kind=object_kind::rs_fold;object.load_number=0;
  result={slot,object.generation,this};observed.result=result;observed.published=true;
  observed.total_ns=clock_ns()-started;report=observed;return true;
}
bool workspace::drop_rs_local_spr_session(rs_local_spr_session_handle handle,error& err) noexcept {
  if(!valid_rs_local_spr_session(handle,err))return false;
  clear_rs_local_spr_session();return true;
}
bool workspace::checkpoint_rs_local_spr_session(rs_local_spr_session_handle handle,const char* path,
    rs_spr_persistence_limits limits,resident_rs_local_spr_persistence_report& report,error& err) noexcept {
  const auto started=clock_ns();if(!valid_rs_local_spr_session(handle,err))return false;
  if(!options_.score_bytes)return fail(err,errc::resource_limit,0,"local SPR persistence needs positive IO bytes");
  if(!admission(options_.score_bytes,false,err))return false;
  report={};
  if(limits.work.max_work>options_.max_node_site_work)limits.work.max_work=options_.max_node_site_work;
  if(limits.max_bytes>options_.input.max_input_bytes)limits.max_bytes=options_.input.max_input_bytes;
  memory_budget io{options_.score_bytes};ogi::stop_source cancellation{};
  const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,stop},workspace_stop{options_.cancellation,stop};
  limits.cancellation=cancellation.get_token();report.session=handle;report.source=local_spr_session_->source;report.attempted=true;
  const bool saved=local_spr_session_->value.checkpoint(path,io,limits,report.persistence,err);
  report.io=observe(io);if(!checked_add(reserved_bytes(),io.limit(),report.reserved_bytes))
    return fail(err,errc::overflow,0,"local SPR checkpoint reservation overflows");
  report.published=saved;report.total_ns=clock_ns()-started;return saved;
}
bool workspace::restore_rs_local_spr_session(const char* name,rs_fold_handle basis_handle,const char* path,
    rs_spr_persistence_limits limits,rs_local_spr_session_handle& result,
    resident_rs_local_spr_persistence_report& report,error& err) noexcept {
  report={};report.source=basis_handle;const auto started=clock_ns();reclaim_rs_budgets();
  if(local_spr_session_)return fail(err,errc::invalid_graph,0,"local SPR session already exists; drop it before restore");
  if(local_spr_session_generation_==__UINT64_MAX__)return fail(err,errc::resource_limit,0,"local SPR session generation exhausted");
  uint32_t unused{};if(!graph_slot(name,unused,err,false))return false;
  const auto* basis=rs_fold_view(basis_handle,err);if(!basis)return false;
  if(!path||!*path||!strcmp(path,"-"))return fail(err,errc::malformed,0,"local SPR restore needs a regular plain archive");
  if(limits.work.max_work>options_.max_node_site_work)limits.work.max_work=options_.max_node_site_work;
  if(limits.max_bytes>options_.input.max_input_bytes)limits.max_bytes=options_.input.max_input_bytes;
  struct stat input{};if(::stat(path,&input))return fail(err,errc::io,0,"cannot inspect local SPR archive");
  if(!S_ISREG(input.st_mode)||input.st_size<0)return fail(err,errc::malformed,0,"local SPR restore needs a regular plain archive");
  const auto bytes=uint64_t(input.st_size);if(bytes>limits.max_bytes)return fail(err,errc::resource_limit,bytes,"local SPR archive byte limit reached");
  limits.max_bytes=bytes;uint64_t extra{};
  if(!total_roles(options_,extra)||!checked_add(extra,options_.score_bytes,extra)||!checked_add(extra,bytes,extra))
    return fail(err,errc::overflow,0,"local SPR restore reservation overflows");
  if(!admission(extra,false,err))return false;
  auto* allocation=memory_->allocate(sizeof(rs_local_spr_session_owner),err);if(!allocation)return false;
  auto* owner=::new(allocation) rs_local_spr_session_owner{};owner->source=basis_handle;memcpy(owner->name,name,strlen(name)+1);
  const uint64_t sizes[]{options_.output_bytes,options_.working_bytes,options_.controller_bytes,
    options_.score_bytes,options_.controller_bytes,options_.output_bytes};
  bool restored=true;
  for(size_t i=0;i<6;++i){auto* block=memory_->allocate(sizeof(rs_budget_holder),err);if(!block){restored=false;break;}
    auto* holder=::new(block) rs_budget_holder{sizes[i],rs_budgets_};rs_budgets_=holder;owner->roles[i]=holder;}
  memory_budget io{options_.score_bytes};ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,stop},workspace_stop{options_.cancellation,stop};limits.cancellation=cancellation.get_token();
  if(restored){const load_options output{.memory=&owner->roles[5]->budget,.storage=options_.storage,.workers=1,
      .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};report.attempted=true;
    restored=owner->value.restore(*basis,path,owner->budgets(),output,io,limits,report.persistence,err);}
  if(restored){const auto& frozen=report.persistence.session.limits;
    if(frozen.local.kernel.work.max_work>options_.max_node_site_work||frozen.local.kernel.max_classes>options_.max_active_sites||
       frozen.local.kernel.tile_classes>options_.tile_sites||frozen.local.max_nodes>options_.max_search_nodes||
       report.persistence.session.preparation.leaves>options_.max_search_leaves){
      restored=false;fail(err,errc::resource_limit,0,"restored local SPR session exceeds current workspace policy");}}
  report.io=observe(io);uint64_t reservation{};
  if(!checked_add(reserved_bytes(),io.limit(),reservation)||!checked_add(reservation,bytes,report.reserved_bytes)){
    restored=false;fail(err,errc::overflow,0,"local SPR restore observed reservation overflows");}
  report.total_ns=clock_ns()-started;
  if(!restored){owner->~rs_local_spr_session_owner();memory_->deallocate(owner);reclaim_rs_budgets();
    report.persistence.storage.completed=report.persistence.storage.restored=false;return false;}
  local_spr_session_=owner;result={local_spr_session_generation_,this};report.session=result;report.published=true;return true;
}
} // namespace ogi_phylo::larch3
