#include <ogi_phylo/larch3.hpp>
#include "larch3_workspace_detail.hpp"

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
  if(object.private_budget){object.private_budget->~memory_budget();memory_->deallocate(object.private_budget);object.private_budget=nullptr;}
  object.name[0]=0;object.load_number=0;object.kind=object_kind::loaded_dag;
  object.generation=detail::next_graph_generation(object.generation);return true;
}
bool workspace::create_rs_fold(const char* destination,object_handle source_handle,rs_limits limits,
    rs_fold_handle& result,resident_rs_fold_report& report,error& err) noexcept {
  report={};report.source=source_handle;timer elapsed{report.total_ns};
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
    auto* budget_allocation=memory_->allocate(sizeof(memory_budget),err);if(!budget_allocation)return false;
    output=::new(budget_allocation) memory_budget{options_.output_bytes};
    auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;
    value=::new(allocation) rs_fold{};report.attempted=true;
    if(options_.cancellation.stop_requested()){
      report.cancelled=true;report.preparation.status=rs_status::incomplete;
      return fail(err,errc::resource_limit,0,"RS fold creation cancelled at a synchronous boundary");
    }
    const load_options options{.memory=output,.storage=options_.storage,.workers=1,
      .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    if(!value->initialize(*source,options,limits,report.preparation,err))return false;
    if(options_.cancellation.stop_requested()){
      report.cancelled=true;report.preparation.status=rs_status::incomplete;
      return fail(err,errc::resource_limit,0,"RS fold creation cancelled before publication");
    }
    return true;
  }();
  if(output)report.output=budget_metrics(*output);
  if(!prepared){
    if(value){value->~rs_fold();memory_->deallocate(value);}
    if(output){output->~memory_budget();memory_->deallocate(output);}
    report.output.current_bytes=0;return false;
  }
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);
  object.fold=value;object.private_budget=output;object.kind=object_kind::rs_fold;object.load_number=0;
  result={slot,object.generation,this};report.result=result;report.published=true;return true;
}
bool workspace::rs_score(rs_fold_handle handle,rs_limits limits,resident_rs_score_report& report,error& err) noexcept {
  report={};report.fold=handle;timer elapsed{report.total_ns};
  report.scoring.resolution=rs_resolution::canonical_left_comb;
  if(limits.max_work>options_.max_node_site_work)limits.max_work=options_.max_node_site_work;
  const auto* source=rs_fold_view(handle,err);if(!source)return false;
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
} // namespace ogi_phylo::larch3
