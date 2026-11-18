#include "rs_local_spr_execution_internal.hpp"

namespace ogi_phylo::rs_local_spr_execution_detail {
namespace {
bool add(uint64_t& value,uint64_t amount,error& err) noexcept {
  uint64_t next{};
  if(!checked_add(value,amount,next))return fail(err,errc::overflow,0,"RS local batch counter overflows");
  value=next;return true;
}
bool store(ogi::span<uint64_t> totals,uint64_t at,uint64_t value,
    rs_context_detail::meter& work,rs_local_spr_score_metrics& report,bool initialize) noexcept {
  if(!work.take())return false;
  uint64_t copies{};
  if(!checked_add(report.batch.copy_bytes,sizeof(uint64_t),copies))
    return fail(work.err,errc::overflow,at,"RS local batch subtotal copy count overflows");
  if(initialize)::new(static_cast<void*>(totals.data+size_t(at))) uint64_t{value};
  else totals[size_t(at)]=value;
  report.batch.copy_bytes=copies;return true;
}
}

bool observe_batch(rs_local_spr_batch_metrics& out,const rs_local_spr_batch_metrics& in,error& err) noexcept {
  if(in.requested>out.requested)out.requested=in.requested;
  if(in.max_cuts_used>out.max_cuts_used)out.max_cuts_used=in.max_cuts_used;
  if(in.metadata_capacity_bytes>out.metadata_capacity_bytes)out.metadata_capacity_bytes=in.metadata_capacity_bytes;
  if(in.subtotal_capacity_bytes>out.subtotal_capacity_bytes)out.subtotal_capacity_bytes=in.subtotal_capacity_bytes;
  if(in.outside_capacity_bytes>out.outside_capacity_bytes)out.outside_capacity_bytes=in.outside_capacity_bytes;
  return add(out.batches_started,in.batches_started,err)&&add(out.batches_completed,in.batches_completed,err)&&
    add(out.freezes,in.freezes,err)&&add(out.cut_replays,in.cut_replays,err)&&
    add(out.target_rows,in.target_rows,err)&&add(out.copy_bytes,in.copy_bytes,err);
}

bool numeric_batch(const batch_plan& plan,uint64_t offset,uint64_t columns,numeric_buffers rows,
    ogi::span<uint64_t> totals,bool initialize,rs_context_detail::meter& work,
    rs_local_spr_score_metrics& report) noexcept {
  uint64_t cells{},last{};
  if(!columns||offset>plan.columns||columns>plan.columns-offset||columns>rows.stride||
     !plan.cuts.size()||plan.cuts.size()>8||!plan.cuts.data||!plan.tree.nodes.size()||
     plan.target_count>totals.size()||(plan.target_count&&!totals.data)||
     !checked_add(plan.first,offset,last)||!checked_add(last,columns,last)||
     !checked_mul(plan.tree.nodes.size(),rows.stride,cells)||
     cells>rows.compact.size()||cells>rows.frozen.size()||cells>rows.prune.size()||rows.stride>rows.raw.size()||
     cells>plan.outside.size()||!plan.outside.data||
     plan.enter.size()!=plan.tree.nodes.size()||plan.leave.size()!=plan.tree.nodes.size()||!plan.enter.data||!plan.leave.data||
     (plan.indexed&&last>plan.global_classes.size()))
    return fail(work.err,errc::invalid_graph,offset,"RS local batch numerical lease is invalid");
  uint64_t target_first{};
  for(const auto& cut:plan.cuts) {
    if(!work.take())return false;
    if(!cut.cut||cut.cut>=plan.tree.nodes.size()||cut.target_first!=target_first||
       cut.patched.size()!=plan.tree.nodes.size()||!cut.patched.data||
       (cut.path.size()&&!cut.path.data)||(cut.targets.size()&&!cut.targets.data)||
       cut.path.size()>plan.tree.nodes.size()||
       !checked_add(target_first,cut.targets.size(),target_first)||target_first>plan.target_count)
      return fail(work.err,errc::invalid_graph,cut.cut,"RS local batch cut geometry is invalid");
    const auto parent=plan.tree.nodes[size_t(cut.cut)].parent;
    if(parent>=plan.tree.nodes.size())
      return fail(work.err,errc::invalid_graph,cut.cut,"RS local batch cut parent is invalid");
    const auto& node=plan.tree.nodes[size_t(parent)];
    if(node.child_count!=2||node.children_begin>plan.tree.children.size()||
       2>plan.tree.children.size()-node.children_begin)
      return fail(work.err,errc::invalid_graph,cut.cut,"RS local batch cut parent is not binary");
  }
  if(target_first!=plan.target_count)
    return fail(work.err,errc::invalid_graph,target_first,"RS local batch target span differs");
  rows.offset=offset;
  if(plan.cuts.size()>report.batch.max_cuts_used)report.batch.max_cuts_used=plan.cuts.size();
  if(initialize)for(uint64_t target=0;target<plan.target_count;++target)
    if(!store(totals,target,0,work,report,true))return false;
  const auto& first=plan.cuts[0];
  cut_plan current{plan.source,plan.context,plan.tree,first.path,first.patched,first.targets,
    first.cut,plan.first,plan.columns,plan.global_classes,plan.indexed};
  if(!add(report.batch.freezes,1,work.err)||!freeze(current,offset,columns,rows,work,report))return false;
  for(const auto& cut:plan.cuts) {
    cut_plan selected{plan.source,plan.context,plan.tree,cut.path,cut.patched,cut.targets,
      cut.cut,plan.first,plan.columns,plan.global_classes,plan.indexed};
    // H is current-cut min+mask storage, not a projected optimum state. Its
    // scalar and all four conditional costs are restored by target_prepared.
    if(!add(report.batch.cut_replays,1,work.err)||!patch(selected,offset,columns,rows,work,report)||
       !prepare_outside(plan,selected,offset,columns,rows,work,report))return false;
    for(uint64_t target=0;target<cut.targets.size();++target) {
      const auto at=cut.target_first+target;
      for(uint64_t col=0;col<columns;++col) {
        uint64_t weighted{},sum{};
        if(!target_prepared(plan,selected,cut.targets[size_t(target)],offset+col,rows,weighted,work,report))return false;
        if(!checked_add(totals[size_t(at)],weighted,sum))
          return fail(work.err,errc::overflow,plan.first+offset+col,"RS local batch target total overflows");
        if(!store(totals,at,sum,work,report,false))return false;
      }
      if(!add(report.batch.target_rows,1,work.err))return false;
    }
  }
  return work.take(0);
}
} // namespace ogi_phylo::rs_local_spr_execution_detail
