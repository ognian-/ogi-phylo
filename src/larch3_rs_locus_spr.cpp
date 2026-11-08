#include <ogi_phylo/larch3_workspace.hpp>
#include "larch3_rs_anchor_internal.hpp"
#include <ogi/new.hpp>
#include <string.h>

namespace ogi_phylo::larch3 {
namespace {
resident_sample_budget observed(const memory_budget& b) noexcept {
  return {b.limit(),b.current(),b.peak(),b.scratch_peak(),b.allocation_count(),b.tracked_copy_bytes()};
}
struct local_timer {uint64_t& out;uint64_t start{clock_ns()};~local_timer(){out=clock_ns()-start;}};
}

rs_local_spr_outcome workspace::create_rs_locus_spr(const char* destination,rs_fold_handle source_handle,
    rs_part_anchor_selector selector,uint64_t selected_slot,rs_local_spr_limits limits,
    rs_fold_handle& result,resident_rs_locus_spr_report& report,error& err) noexcept {
  report={};report.source=source_handle;report.slot=selected_slot;report.anchor_leaves=selector.leaves;
  local_timer elapsed{report.total_ns};reclaim_rs_budgets();
  auto& kernel=limits.kernel;
  if(kernel.work.max_work>options_.max_node_site_work)kernel.work.max_work=options_.max_node_site_work;
  if(kernel.max_classes>options_.max_active_sites)kernel.max_classes=options_.max_active_sites;
  if(kernel.tile_classes>options_.tile_sites)kernel.tile_classes=options_.tile_sites;
  if(limits.max_nodes>options_.max_search_nodes)limits.max_nodes=options_.max_search_nodes;
  report.max_work=kernel.work.max_work;report.max_classes=kernel.max_classes;
  report.tile_classes=kernel.tile_classes;report.max_trials=limits.max_trials;
  uint32_t output_slot{};
  if(!graph_slot(destination,output_slot,err))return rs_local_spr_outcome::unavailable;
  const auto* source=rs_fold_view(source_handle,err);if(!source)return rs_local_spr_outcome::unavailable;
  if(!limits.workers||limits.workers>64){
    fail(err,errc::invalid_graph,limits.workers,"RS local workers must be1..64");
    return rs_local_spr_outcome::unavailable;
  }
  auto* source_budget=objects_[source_handle.slot].private_budget;
  if(!selector.leaves||selected_slot>1||source->metrics().root_union){
    fail(err,errc::unsupported,selector.leaves,"RS local SPR needs a proper fixed anchor and slot 0 or 1");
    return rs_local_spr_outcome::unavailable;
  }
  if(!kernel.tile_classes||kernel.tile_classes>64){
    fail(err,errc::invalid_graph,kernel.tile_classes,"RS local SPR tile width must be 1..64");
    return rs_local_spr_outcome::unavailable;
  }
  ogi::stop_source cancellation{};
  const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{kernel.cancellation,stop},workspace_stop{options_.cancellation,stop};
  kernel.cancellation=cancellation.get_token();report.attempted=true;
  const auto take=[&]() noexcept {
    if(kernel.cancellation.stop_requested()){
      report.cancelled=true;return fail(err,errc::resource_limit,report.work,"RS local SPR selector cancelled");
    }
    if(report.work==kernel.work.max_work)
      return fail(err,errc::resource_limit,report.work,"RS local SPR selector work limit reached");
    ++report.work;++report.selector_work;return true;
  };
  if(!detail::select_part_anchor(*source,selector.leaves,&selector.descendant,kernel,report.anchor_cut,
      report.work,report.selector_work,report.cancelled,false,err))return rs_local_spr_outcome::unavailable;
  if(!take())return rs_local_spr_outcome::unavailable;
  const auto* anchor=source->node(report.anchor_cut);
  if(!anchor||anchor->partition_count!=1){
    fail(err,errc::unsupported,report.anchor_cut,"RS local SPR anchor must be fixed binary");
    return rs_local_spr_outcome::unavailable;
  }
  const auto* partition=source->partition(anchor->partitions_begin);
  if(!partition||partition->slot_count!=2){
    fail(err,errc::unsupported,report.anchor_cut,"RS local SPR anchor must have two ordered children");
    return rs_local_spr_outcome::unavailable;
  }
  for(uint64_t side=0;side<2;++side){
    if(!take())return rs_local_spr_outcome::unavailable;
    const auto* child=source->slot(partition->slots_begin+side);
    if(!child||child->alternative_count!=1){
      fail(err,errc::unsupported,side,"RS local SPR anchor child must be fixed");
      return rs_local_spr_outcome::unavailable;
    }
    if(side==selected_slot)report.part_cut=source->alternative(child->alternatives_begin);
  }
  const auto* part=source->node(report.part_cut);
  if(!part||part->clade.count>options_.max_search_leaves){
    fail(err,errc::resource_limit,report.part_cut,"RS local SPR selected child exceeds the leaf limit");
    return rs_local_spr_outcome::unavailable;
  }
  report.part_leaves=part->clade.count;
  if(!options_.working_bytes||!options_.controller_bytes||!options_.score_bytes||!options_.output_bytes){
    fail(err,errc::resource_limit,0,"RS local SPR needs positive context, owner, scratch and output budgets");
    return rs_local_spr_outcome::unavailable;
  }
  uint64_t extra{};
  if(!checked_add(options_.working_bytes,options_.controller_bytes,extra)||
      !checked_add(extra,options_.score_bytes,extra)||!checked_add(extra,options_.output_bytes,extra)||
      !checked_add(reserved_bytes(),extra,report.reserved_bytes)){
    fail(err,errc::overflow,0,"RS local SPR reservations overflow");return rs_local_spr_outcome::unavailable;
  }
  if(!admission(extra,false,err))return rs_local_spr_outcome::unavailable;
  memory_budget context_memory{options_.working_bytes},owner_memory{options_.controller_bytes},scratch{options_.score_bytes};
  memory_budget* output{};rs_fold* value{};
  const auto remaining=[&]() noexcept {auto next=kernel;next.work.max_work-=report.work;return next;};
  const auto consume=[&](uint64_t amount,uint64_t& phase) noexcept {
    phase=amount;
    if(!checked_add(report.work,amount,report.work)||report.work>kernel.work.max_work)
      return fail(err,errc::overflow,0,"RS local SPR exceeded the command work allowance");
    return true;
  };
  auto outcome=rs_local_spr_outcome::unavailable;
  const bool usable=[&]() noexcept {
    ::ogi_phylo::rs_context context{};rs_local_spr problem{};
    const bool contextual=context.initialize(*source,report.part_cut,context_memory,scratch,remaining(),report.context,err);
    if(!consume(report.context.work,report.context_work)||!contextual)return false;
    auto preparation=limits;preparation.kernel=remaining();
    const bool prepared=problem.initialize(context,owner_memory,scratch,preparation,report.preparation,err);
    if(!consume(report.preparation.work,report.preparation_work)||!prepared)return false;
    auto* holder_allocation=memory_->allocate(sizeof(rs_budget_holder),err);if(!holder_allocation)return false;
    auto* holder=::new(holder_allocation) rs_budget_holder{options_.output_bytes,rs_budgets_};
    rs_budgets_=holder;output=&holder->budget;
    auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;
    value=::new(allocation) rs_fold{};
    const load_options owned{.memory=output,.storage=options_.storage,.workers=1,
      .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    auto sweep=limits;sweep.kernel=remaining();
    if(sweep.kernel.tile_classes>report.preparation.tile_classes)sweep.kernel.tile_classes=report.preparation.tile_classes;
    outcome=problem.sweep(*value,owned,sweep,report.optimization,err);
    return consume(report.optimization.work,report.sweep_work)&&outcome!=rs_local_spr_outcome::unavailable;
  }();
  report.context_owner=observed(context_memory);report.owner=observed(owner_memory);report.scratch=observed(scratch);
  if(output)report.output=observed(*output);
  report.cancelled=report.cancelled||report.context.cancelled||report.preparation.cancelled||report.optimization.cancelled;
  if(!usable){
    if(value){value->~rs_fold();memory_->deallocate(value);}
    reclaim_rs_budgets();report.output.current_bytes=0;return rs_local_spr_outcome::unavailable;
  }
  auto& object=objects_[output_slot];memcpy(object.name,destination,strlen(destination)+1);
  object.private_budget=value->shares_backing(*source)?source_budget:output;
  object.fold=value;object.kind=object_kind::rs_fold;object.load_number=0;
  result={output_slot,object.generation,this};report.result=result;report.published=true;
  reclaim_rs_budgets();return outcome;
}
} // namespace ogi_phylo::larch3
