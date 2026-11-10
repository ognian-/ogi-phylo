#include "rs_local_spr_execution_internal.hpp"
#include <ogi/atomic.hpp>

namespace ogi_phylo::rs_local_spr_execution_detail {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
using rs_context_detail::cost_row;
using rs_context_detail::meter;
using rs_context_detail::sum_cost;
bool add(uint64_t& value,uint64_t amount,error& err) noexcept {
  uint64_t next{};
  if(!checked_add(value,amount,next))return fail(err,errc::overflow,0,"RS local SPR counter overflows");
  value=next;return true;
}
bool combine(const cost_row& left,const cost_row& right,cost_row& out,meter& work) noexcept {
  uint64_t inside[4]{};
  for(unsigned t=0;t<4;++t){
    if(!work.take()||!sum_cost(left.cost[t],right.cost[t],inside[t],work.err))return false;
  }
  for(unsigned a=0;a<4;++a){
    auto best=none;
    for(unsigned t=0;t<4;++t){
      uint64_t value{};
      if(!work.take()||!sum_cost(inside[t],uint64_t(a!=t),value,work.err))return false;
      if(value<best)best=value;
    }
    if(best==none)return fail(work.err,errc::invalid_graph,0,"RS local SPR response has no finite state");
    out.cost[a]=best;
  }
  return true;
}
uint64_t sibling(const cut_plan& plan,uint64_t cut) noexcept {
 const auto& node=plan.tree.nodes[size_t(plan.tree.nodes[size_t(cut)].parent)];
 const auto a=plan.tree.children[size_t(node.children_begin)];
 return a==cut?plan.tree.children[size_t(node.children_begin+1)]:a;
}
}
bool close_context(const cost_row& attached,const rs_context_row& row,uint64_t& weighted,meter& work) noexcept {
  auto best=none;
  for(unsigned a=0;a<4;++a){
    uint64_t value{};
    if(!work.take()||!sum_cost(attached.cost[a],row.outside[a],value,work.err))return false;
    if(value<best)best=value;
  }
  if(best==none)return fail(work.err,errc::invalid_graph,row.class_id,"RS local SPR contextual candidate is infeasible");
  if(!checked_mul(best,row.weight,weighted))return fail(work.err,errc::overflow,row.class_id,"RS local SPR weighted score overflows");
  return true;
}
bool freeze(const cut_plan& plan,uint64_t offset,uint64_t columns,numeric_buffers rows,meter& work,rs_local_spr_score_metrics& report) noexcept {
  if(offset>plan.columns||columns>plan.columns-offset||columns>rows.stride)
    return fail(work.err,errc::invalid_graph,offset,"RS local numerical column lease is invalid");
  const auto& tree=plan.tree;
  auto& compact=rows.compact;auto& raw=rows.raw;auto& frozen=rows.frozen;
  const uint64_t stride=rows.stride;
  const auto first=plan.first+offset;

    const auto* source=&plan.source;
    const bool loaded=plan.indexed?
      rs_context_detail::inside_tile_indexed(*source,source->observations(),tree,plan.global_classes,
        first,columns,stride,compact,raw,work,report.frozen_cells):
      rs_context_detail::inside_tile(*source,source->observations(),tree,first,columns,stride,
        compact,raw,work,report.frozen_cells);
    if(!loaded)return false;
    // Existing fixed-inside leaves calculate exact unit-edge responses. Expand
    // those into four full-width costs; outside rows are never compressed.
    for(size_t id=0;id<tree.nodes.size();++id)for(uint64_t col=0;col<columns;++col){
      const auto& message=compact[size_t(id*stride+col)];
      if(!message.states||message.states>15||message.minimum==none)
        return fail(work.err,errc::invalid_graph,id,"RS local SPR frozen inside response is invalid");
      auto& row=frozen[size_t(id*stride+col)];
      for(unsigned a=0;a<4;++a)
        if(!work.take()||!sum_cost(message.minimum,uint64_t(!(message.states&(1u<<a))),row.cost[a],work.err))return false;
    }
    return work.take(0);
  }
bool patch(const cut_plan& plan,uint64_t offset,uint64_t columns,numeric_buffers rows,meter& work,rs_local_spr_score_metrics& report) noexcept {
  if(offset>plan.columns||columns>plan.columns-offset||columns>rows.stride)
    return fail(work.err,errc::invalid_graph,offset,"RS local numerical column lease is invalid");
  const auto& tree=plan.tree;
  const auto& path=plan.path;const auto& patched=plan.patched;
  auto& frozen=rows.frozen;auto& prune=rows.prune;
  const uint64_t stride=rows.stride;
  const auto cut=plan.cut;
  const auto residual=[&](uint64_t local,uint64_t col) noexcept ->const cost_row& {return patched[size_t(local)]?prune[size_t(local*stride+col)]:frozen[size_t(local*stride+col)];};

    const auto suppressed=tree.nodes[size_t(cut)].parent,bridge=sibling(plan,cut);
    // Only the suppressed parent's proper ancestors change after pruning.
    // Every other local response is read directly from the frozen tile.
    for(auto ancestor:path){
      const auto& node=tree.nodes[size_t(ancestor)];
      auto a=tree.children[size_t(node.children_begin)],b=tree.children[size_t(node.children_begin+1)];
      if(a==suppressed)a=bridge;
      if(b==suppressed)b=bridge;
      for(uint64_t col=0;col<columns;++col){
        if(!work.take()||!add(report.patched_cells,1,work.err)||
           !add(report.reused_rows,uint64_t(!patched[size_t(a)])+uint64_t(!patched[size_t(b)]),work.err)||
           !combine(residual(a,col),residual(b,col),prune[size_t(ancestor*stride+col)],work))return false;
      }
    }
    ++report.tiles;return work.take(0);
  }
bool tile(const cut_plan& plan,uint64_t offset,uint64_t columns,numeric_buffers rows,meter& work,rs_local_spr_score_metrics& report) noexcept {
  return freeze(plan,offset,columns,rows,work,report)&&patch(plan,offset,columns,rows,work,report);
}
bool target_cost(const cut_plan& plan,uint64_t target,uint64_t column,numeric_buffers rows,uint64_t& weighted,meter& work,rs_local_spr_score_metrics& report) noexcept {
  if(column>=plan.columns||column<rows.offset||column-rows.offset>=rows.stride||target>=plan.tree.nodes.size())
    return fail(work.err,errc::invalid_graph,target,"RS local numerical target lease is invalid");
  const auto& tree=plan.tree;const auto& context=plan.context;
  const auto& patched=plan.patched;
  auto& frozen=rows.frozen;auto& prune=rows.prune;
  const uint64_t stride=rows.stride;
  const auto cut=plan.cut;
  const auto col=column-rows.offset,first=plan.first+rows.offset;
  const auto residual=[&](uint64_t local,uint64_t col) noexcept ->const cost_row& {return patched[size_t(local)]?prune[size_t(local*stride+col)]:frozen[size_t(local*stride+col)];};

    const auto suppressed=tree.nodes[size_t(cut)].parent,bridge=sibling(plan,cut);
    const auto grand=tree.nodes[size_t(suppressed)].parent;
    const auto parent=[&](uint64_t id) noexcept {
      const auto p=tree.nodes[size_t(id)].parent;return p==suppressed?grand:p;
    };
    cost_row carried{};
    if(!work.take()||!add(report.patched_cells,1,work.err)||!add(report.reused_rows,2,work.err)||
       !combine(frozen[size_t(cut*stride+col)],residual(target,col),carried,work))return false;
    auto child=target,ancestor=parent(target);uint64_t depth{};
    while(ancestor!=none){
      if(!work.take())return false;
      if(ancestor>=tree.nodes.size()||++depth>tree.nodes.size())
        return fail(work.err,errc::invalid_graph,target,"RS local SPR graft path is invalid");
      const auto& node=tree.nodes[size_t(ancestor)];
      auto a=tree.children[size_t(node.children_begin)],b=tree.children[size_t(node.children_begin+1)];
      if(a==suppressed)a=bridge;
      if(b==suppressed)b=bridge;
      if(a!=child&&b!=child)return fail(work.err,errc::invalid_graph,target,"RS local SPR graft is not on the residual path");
      const auto other=a==child?b:a;cost_row next{};
      if(!add(report.patched_cells,1,work.err)||!add(report.reused_rows,1,work.err)||
         !combine(carried,residual(other,col),next,work))return false;
      carried=next;child=ancestor;ancestor=parent(ancestor);
    }
    auto class_id=first+col;
    if(plan.indexed){
      if(class_id>=plan.global_classes.size())return fail(work.err,errc::invalid_graph,class_id,"RS local outside class map is unavailable");
      if(!work.take())return false;
      class_id=plan.global_classes[size_t(class_id)];
    }
    const auto* row=context.row(class_id);if(!row)return fail(work.err,errc::invalid_graph,class_id,"RS local SPR context row is unavailable");
    // carried includes the part's incoming unit edge, so join against O at
    // its parent state. Every full outside cost and its weighted baseline is
    // retained, including the root's fixed-reference 0/INF boundary.
    return close_context(carried,*row,weighted,work);
  }
namespace {
bool numeric_tile(const cut_plan& plan,uint64_t offset,uint64_t columns,numeric_buffers rows,
    ogi::span<uint64_t> totals,bool initialize,meter& work,rs_local_spr_score_metrics& report) noexcept {
  if(totals.size()<plan.targets.size())return fail(work.err,errc::invalid_graph,0,"RS local target subtotal extent differs");
  rows.offset=offset;
  if(initialize)for(size_t i=0;i<plan.targets.size();++i){if(!work.take())return false;totals[i]=0;}
  if(!tile(plan,offset,columns,rows,work,report))return false;
  for(size_t target=0;target<plan.targets.size();++target)for(uint64_t col=0;col<columns;++col){
    uint64_t weighted{};
    if(!target_cost(plan,plan.targets[target],offset+col,rows,weighted,work,report))return false;
    if(!checked_add(totals[target],weighted,totals[target]))
      return fail(work.err,errc::overflow,plan.first+offset+col,"RS local SPR target total overflows");
  }
  return work.take(0);
}
bool absorb(meter& work,uint64_t amount) noexcept {
  if(work.work>work.limits.work.max_work||amount>work.limits.work.max_work-work.work)
    return fail(work.err,errc::overflow,work.work,"RS local admitted lane exceeded remaining WORK");
  work.work+=amount;return true;
}
bool observe(rs_local_spr_score_metrics& out,const rs_local_spr_score_metrics& in,error& err) noexcept {
  return add(out.tiles,in.tiles,err)&&add(out.frozen_cells,in.frozen_cells,err)&&
    add(out.patched_cells,in.patched_cells,err)&&add(out.reused_rows,in.reused_rows,err)&&
    observe_batch(out.batch,in.batch,err);
}
bool charge(uint64_t payload,uint64_t& total) noexcept {
  uint64_t bytes{};return checked_add(payload,16,bytes)&&checked_add(total,bytes,total);
}
bool scratch_plan(uint64_t nodes,uint64_t width,size_t lanes,uint64_t targets,uint64_t& bytes) noexcept {
  const auto bank=ogi::owned_object_array<lane>::allocation_bytes(lanes);
  uint64_t jobs{};bytes=0;
  if(!bank||!checked_mul(lanes,sizeof(job),jobs)||!charge(*bank,bytes)||!charge(jobs,bytes))return false;
  for(size_t i=0;i<lanes;++i){
    const auto stride=width/lanes+uint64_t(i<width%lanes);uint64_t cells{},compact{},plane{},raw{},totals{};
    if(!checked_mul(nodes,stride,cells)||!checked_mul(cells,sizeof(rs_context_detail::message),compact)||
       !checked_mul(cells,sizeof(cost_row),plane)||!checked_mul(stride,sizeof(cost_row),raw)||
       !checked_mul(targets,sizeof(uint64_t),totals)||compact>__SIZE_MAX__||plane>__SIZE_MAX__||
       raw>__SIZE_MAX__||totals>__SIZE_MAX__||!charge(compact,bytes)||!charge(raw,bytes)||
       !charge(plane,bytes)||!charge(plane,bytes)||!charge(totals,bytes))return false;
  }
  return true;
}
void* acquire_lane(void* opaque,size_t bytes) noexcept {
  auto& current=*static_cast<context*>(opaque);
  return current.scratch.allocate(bytes,current.allocation_error,true);
}
void release_lane(void* opaque,void* pointer) noexcept {
  static_cast<context*>(opaque)->scratch.deallocate(pointer);
}
void clear_borrows(context& owner) noexcept {
  for(uint64_t i=0;i<owner.jobs_live;++i)owner.jobs.data()[size_t(i)]={};
  for(size_t i=0;i<owner.lanes.size();++i){owner.lanes[i].plan=nullptr;owner.lanes[i].batch=nullptr;}
}
struct context_leases {
  context& owner;
  ~context_leases(){clear_borrows(owner);}
};
}
bool pool::ensure(uint32_t workers,uint64_t classes,error& err) noexcept {
  if(attempted)return workers==requested||fail(err,errc::invalid_graph,workers,"RS local shared executor policy changed");
  attempted=true;requested=workers;
  if(!workers||workers>64)return fail(err,errc::invalid_graph,workers,"RS local workers must be1..64");
  capacity=classes<workers?uint32_t(classes):workers;
  if(capacity<2){capacity=1;fallback=workers>1;return true;}
  sampling_batch_options options{};options.memory=&controller;options.workers=capacity;
  options.aggregate_owned_bytes=controller.limit(); // No caller token reaches workers.
  sampling_executor_plan plan{};
  if(!sampling_executor::requirements(capacity,options,plan,err))return false;
  if(plan.owned_bytes>controller.limit()-controller.current()){fallback=true;capacity=1;return true;}
  const auto before=controller.current();const bool ready=executor.initialize(capacity,options,err);
  owned_bytes=controller.current()-before;stack_bytes=ready?plan.runtime.stack_bytes:0;
  prepared=ready;return ready;
}
void context::retire() noexcept {
  clear_borrows(*this);
  lanes.reset();jobs=buffer<job>{scratch,true};nodes=width=target_capacity=jobs_live=0;
}
bool context::prepare(uint64_t node_count,uint64_t tile_width,error& err,uint64_t targets) noexcept {
  const auto wanted=targets?targets:node_count;
  if(lanes.size()&&nodes==node_count&&width==tile_width&&target_capacity>=wanted&&
     (targets||(lanes[0].totals.size()>=node_count&&jobs.size()>=lanes.size())))return true;
  retire();const auto maximum=uint64_t(runtime.capacity)<tile_width?uint64_t(runtime.capacity):tile_width;
  size_t selected{};uint64_t expected{};const auto available=scratch.limit()-scratch.current();
  for(auto count=maximum;count>=2;--count){
    uint64_t required{};
    if(scratch_plan(node_count,tile_width,size_t(count),wanted,required)&&required<=available){selected=size_t(count);expected=required;break;}
  }
  if(!selected){report.serial_fallback=true;return true;}
  const auto before=scratch.current();
  struct observation {
    context& owner;uint64_t before;
    ~observation(){const auto used=owner.scratch.current()-before;
      if(used>owner.report.scratch_peak_bytes)owner.report.scratch_peak_bytes=used;}
  } observed{*this,before};
  allocation_error={};const auto allocated=lanes.try_allocate(selected,{this,acquire_lane,release_lane});
  if(!allocated){
    if(allocation_error.code!=errc::none)err=allocation_error;
    else fail(err,errc::overflow,selected,"RS local lane bank extent overflows");
    return false;
  }
  for(size_t i=0;i<selected;++i)if(!lanes.try_emplace_back(scratch))
    return fail(err,errc::invalid_graph,i,"RS local constructed lane prefix differs");
  if(!(targets?jobs.reserve(selected,err):jobs.resize(selected,err)))return false;
  if(!targets)jobs_live=selected;
  for(size_t i=0;i<selected;++i){
    auto& current=lanes[i];current.stride=tile_width/selected+uint64_t(i<tile_width%selected);uint64_t cells{};
    if(!checked_mul(node_count,current.stride,cells)||cells>__SIZE_MAX__||node_count>__SIZE_MAX__)
      return fail(err,errc::overflow,node_count,"RS local lane extent overflows");
    if(!current.compact.resize(size_t(cells),err)||!current.raw.resize(size_t(current.stride),err)||
       !current.frozen.resize(size_t(cells),err)||!current.prune.resize(size_t(cells),err))return false;
    // Batch subtotal lifetimes/zero stores begin under the lane meter, and job
    // records under coordinator admission. Legacy banks keep their old size.
    if(!(targets?current.totals.reserve(size_t(wanted),err):current.totals.resize(size_t(wanted),err)))return false;
  }
  if(scratch.current()-before!=expected)return fail(err,errc::invalid_graph,expected,"RS local lane backing differs from admission");
  nodes=node_count;width=tile_width;target_capacity=wanted;return true;
}
bool execute_tile(context* execution,const cut_plan& plan,numeric_buffers serial,buffer<uint64_t>& totals,
    meter& work,rs_local_spr_score_metrics& report) noexcept {
  const auto scalar=[&]() noexcept {
    const auto before=work.work;
    const bool computed=numeric_tile(plan,0,plan.columns,serial,{totals.data(),totals.size()},false,work,report);
    if(!execution)return computed;
    auto& runtime=execution->report;if(!runtime.workers_used)runtime.workers_used=1;
    return add(runtime.serial_tiles,1,work.err)&&add(runtime.kernel_work,work.work-before,work.err)&&computed;
  };
  if(!execution||!execution->runtime.prepared||plan.columns<2)return scalar();
  auto& c=*execution;auto& runtime=c.report;
  if(!c.prepare(plan.tree.nodes.size(),serial.stride,work.err))return false;
  const auto active=c.lanes.size()<plan.columns?c.lanes.size():size_t(plan.columns);
  if(active<2)return scalar();
  if(!work.take()||!add(runtime.planning_work,1,work.err))return false;
  // Contiguous inside<=9N, expanded frozen=4N, prune<=21P;
  // indexed inside adds N map reads; each target adds one outside map read.
  uint64_t inside{},path{},target{},per_class{},kernel{},rows{},metadata{},required{};
  const auto n=uint64_t(plan.tree.nodes.size()),t=uint64_t(plan.targets.size());
  const bool bounded=checked_mul(n,plan.indexed?14:13,inside)&&checked_mul(plan.path.size(),21,path)&&
    checked_mul(n,21,target)&&checked_add(target,plan.indexed?5:4,target)&&checked_mul(t,target,target)&&
    checked_add(inside,path,per_class)&&checked_add(per_class,target,per_class)&&
    checked_mul(plan.columns,per_class,kernel)&&checked_mul(t,active,rows)&&checked_mul(rows,2,rows)&&
    checked_mul(active,2,metadata)&&checked_add(kernel,rows,required)&&checked_add(required,metadata,required);
  if(!bounded||work.work>work.limits.work.max_work||required>work.limits.work.max_work-work.work){
    if(!add(runtime.serial_tail_tiles,1,work.err))return false;
    return scalar();
  }
  context_leases lease{c};
  uint64_t offset{};
  for(size_t i=0;i<active;++i){
    if(!work.take()||!add(runtime.planning_work,1,work.err))return false;
    auto& lane=c.lanes[i];lane.plan=&plan;lane.batch=nullptr;lane.offset=offset;
    lane.count=plan.columns/active+uint64_t(i<plan.columns%active);offset+=lane.count;
    lane.report={};lane.problem={};lane.status=lane_status::pending;
    uint64_t numeric{};
    if(lane.count>lane.stride||!checked_mul(lane.count,per_class,numeric)||!checked_add(numeric,t,lane.limit))
      return fail(work.err,errc::overflow,plan.first,"RS local lane WORK bound overflows");
    c.jobs[i]={&lane,&c.active,&c.peak};
  }
  if(!work.take(0))return false;
  const bool executed=c.runtime.executor.run_rs_local_spr_tiles(c.jobs.data(),active,runtime,work.err);
  const auto cause=work.err;if(c.peak>runtime.peak_active_jobs)runtime.peak_active_jobs=c.peak;
  bool accounted=true;
  for(size_t i=0;i<active;++i){
    const auto& lane=c.lanes[i];
    const bool metadata_counted=absorb(work,1)&&add(runtime.planning_work,1,work.err);
    const bool numerical=absorb(work,lane.report.work)&&add(runtime.kernel_work,lane.report.work,work.err)&&observe(report,lane.report,work.err);
    accounted=metadata_counted&&numerical&&accounted;
  }
  if(!accounted)return false;
  if(!executed){work.err=cause;return false;}
  for(size_t target=0;target<plan.targets.size();++target)for(size_t i=0;i<active;++i){
    if(!absorb(work,1)||!add(runtime.reduction_work,1,work.err))return false;
    if(!checked_add(totals[target],c.lanes[i].totals[target],totals[target]))
      return fail(work.err,errc::overflow,plan.first,"RS local parallel weighted total overflows");
  }
  if(!work.take(0)){runtime.cancelled=runtime.cancelled||work.cancelled;return false;}
  return true;
}
bool execute_batch(context* execution,const batch_plan& plan,numeric_buffers serial,buffer<uint64_t>& totals,
    memory_budget& scratch,meter& work,rs_local_spr_score_metrics& report) noexcept {
  if(!plan.columns||!plan.target_count||plan.target_count>totals.size()||!totals.data()||
     !plan.cuts.size()||plan.cuts.size()>8||!plan.cuts.data)
    return fail(work.err,errc::invalid_graph,plan.first,"RS local batch execution needs active targets and columns");
  const auto capacity=[&]() noexcept {
    uint64_t bytes{};
    if(!checked_mul(totals.capacity(),sizeof(uint64_t),bytes))
      return fail(work.err,errc::overflow,plan.target_count,"RS local batch subtotal capacity overflows");
    if(execution)for(size_t i=0;i<execution->lanes.size();++i) {
      uint64_t payload{};
      if(!checked_mul(execution->lanes[i].totals.capacity(),sizeof(uint64_t),payload)||!checked_add(bytes,payload,bytes))
        return fail(work.err,errc::overflow,plan.target_count,"RS local batch lane capacity overflows");
    }
    if(bytes>report.batch.subtotal_capacity_bytes)report.batch.subtotal_capacity_bytes=bytes;
    return true;
  };
  const auto scalar=[&]() noexcept {
    if(!capacity())return false;
    const auto before=work.work,copies=report.batch.copy_bytes;
    const bool computed=numeric_batch(plan,0,plan.columns,serial,{totals.data(),totals.size()},false,work,report);
    scratch.note_copy(report.batch.copy_bytes-copies);
    if(!execution)return computed;
    auto& runtime=execution->report;if(!runtime.workers_used)runtime.workers_used=1;
    const auto cause=work.err;
    const bool counted=add(runtime.serial_tiles,1,work.err)&&add(runtime.kernel_work,work.work-before,work.err);
    runtime.cancelled=runtime.cancelled||work.cancelled;
    if(!counted)return false;
    if(!computed)work.err=cause;
    return computed;
  };
  if(!execution||!execution->runtime.prepared||plan.columns<2)return scalar();
  auto& c=*execution;auto& runtime=c.report;
  const bool prepared=c.prepare(plan.tree.nodes.size(),serial.stride,work.err,plan.target_count);
  const auto preparation_error=work.err;
  const bool observed=capacity();
  if(!prepared){work.err=preparation_error;return false;}
  if(!observed)return false;
  const auto active=c.lanes.size()<plan.columns?c.lanes.size():size_t(plan.columns);
  if(active<2)return scalar();
  if(!work.take()||!add(runtime.planning_work,1,work.err))return false;
  // Freeze once per lease; each cut patches its path. A target's existing
  // four-state graft bound gains one metered subtotal store per class.
  uint64_t inside{},paths{},target{},per_class{},kernel{},controls{},initialization{},reduction{},metadata{},required{};
  const auto n=uint64_t(plan.tree.nodes.size()),t=plan.target_count,cut_count=uint64_t(plan.cuts.size());
  bool bounded=checked_mul(n,plan.indexed?14:13,inside);
  for(const auto& cut:plan.cuts) {
    if(!work.take()||!add(runtime.planning_work,1,work.err))return false;
    uint64_t part{};
    bounded=checked_mul(cut.path.size(),21,part)&&checked_add(paths,part,paths)&&bounded;
  }
  bounded=checked_mul(n,21,target)&&checked_add(target,plan.indexed?6:5,target)&&
    checked_mul(t,target,target)&&checked_add(inside,paths,per_class)&&checked_add(per_class,target,per_class)&&
    checked_mul(plan.columns,per_class,kernel)&&checked_add(t,cut_count,controls)&&
    checked_mul(controls,active,initialization)&&checked_mul(t,active,reduction)&&
    checked_mul(active,2,metadata)&&checked_add(kernel,initialization,required)&&
    checked_add(required,reduction,required)&&checked_add(required,metadata,required)&&bounded;
  if(!bounded||work.work>work.limits.work.max_work||required>work.limits.work.max_work-work.work) {
    if(!add(runtime.serial_tail_tiles,1,work.err))return false;
    return scalar();
  }
  context_leases borrowed{c};
  uint64_t offset{};
  for(size_t i=0;i<active;++i) {
    if(!work.take()||!add(runtime.planning_work,1,work.err))return false;
    auto& current=c.lanes[i];current.plan=nullptr;current.batch=&plan;current.offset=offset;
    current.count=plan.columns/active+uint64_t(i<plan.columns%active);offset+=current.count;
    current.report={};current.problem={};current.status=lane_status::pending;
    uint64_t numeric{};
    if(current.count>current.stride||!checked_mul(current.count,per_class,numeric)||
       !checked_add(numeric,t,numeric)||!checked_add(numeric,cut_count,current.limit))
      return fail(work.err,errc::overflow,plan.first,"RS local batch lane WORK bound overflows");
    ::new(static_cast<void*>(c.jobs.data()+i)) job{&current,&c.active,&c.peak};
    if(i>=c.jobs_live)c.jobs_live=i+1;
  }
  if(!work.take(0))return false;
  const bool executed=c.runtime.executor.run_rs_local_spr_tiles(c.jobs.data(),active,runtime,work.err);
  const auto cause=work.err;if(c.peak>runtime.peak_active_jobs)runtime.peak_active_jobs=c.peak;
  bool accounted=true;
  for(size_t i=0;i<active;++i) {
    const auto& current=c.lanes[i];
    scratch.note_copy(current.report.batch.copy_bytes);
    const bool metadata_counted=absorb(work,1)&&add(runtime.planning_work,1,work.err);
    const bool numerical=absorb(work,current.report.work)&&add(runtime.kernel_work,current.report.work,work.err)&&
      observe(report,current.report,work.err);
    accounted=metadata_counted&&numerical&&accounted;
  }
  if(!accounted)return false;
  if(!executed){work.err=cause;return false;}
  for(uint64_t target_id=0;target_id<t;++target_id)for(size_t i=0;i<active;++i) {
    if(!absorb(work,1)||!add(runtime.reduction_work,1,work.err))return false;
    uint64_t total{},copies{};
    if(!checked_add(totals[size_t(target_id)],c.lanes[i].totals.data()[size_t(target_id)],total))
      return fail(work.err,errc::overflow,plan.first,"RS local batch parallel total overflows");
    if(!checked_add(report.batch.copy_bytes,sizeof(uint64_t),copies))
      return fail(work.err,errc::overflow,target_id,"RS local batch reduction copy count overflows");
    totals[size_t(target_id)]=total;report.batch.copy_bytes=copies;scratch.note_copy(sizeof(uint64_t));
  }
  if(!work.take(0)){runtime.cancelled=runtime.cancelled||work.cancelled;return false;}
  return true;
}
void lane::run() noexcept {
  struct lease {lane& current;~lease(){current.plan=nullptr;current.batch=nullptr;}} borrowed{*this};
  status=lane_status::running;report={};problem={};bool cancelled{};
  rs_context_limits limits{.work={limit}}; // Empty caller token: bounded synchronous kernel.
  meter work{limits,report.work,cancelled,problem};
  const bool completed=[&]() noexcept {
    if(bool(plan)==bool(batch)||!count||count>stride)
      return fail(problem,errc::invalid_graph,offset,"RS local lane column lease is invalid");
    if(batch) {
      if(offset>batch->columns||count>batch->columns-offset)
        return fail(problem,errc::invalid_graph,offset,"RS local lane batch lease is invalid");
      return numeric_batch(*batch,offset,count,{compact,raw,frozen,prune,stride,offset},
        {totals.data(),totals.capacity()},true,work,report);
    }
    if(offset>plan->columns||count>plan->columns-offset)
      return fail(problem,errc::invalid_graph,offset,"RS local lane column lease is invalid");
    return numeric_tile(*plan,offset,count,{compact,raw,frozen,prune,stride,offset},
      {totals.data(),totals.size()},true,work,report);
  }();
  status=completed?lane_status::succeeded:lane_status::failed;
}
void job::run() noexcept {
  const auto running=ogi::atomic_fetch_add(active,uint64_t{1},ogi::memory_order::relaxed)+1;
  auto largest=ogi::atomic_load(peak,ogi::memory_order::relaxed);
  while(largest<running&&!ogi::atomic_compare_exchange_weak(peak,&largest,running,
      ogi::memory_order::relaxed,ogi::memory_order::relaxed)){}
  input->run();(void)ogi::atomic_fetch_sub(active,uint64_t{1},ogi::memory_order::relaxed);
}
} // namespace ogi_phylo::rs_local_spr_execution_detail
