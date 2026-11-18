#include "rs_local_spr_execution_internal.hpp"
#include <ogi/atomic.hpp>

namespace ogi_phylo::rs_local_spr_execution_detail {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
using rs_context_detail::cost_row;
using rs_context_detail::message;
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
    // those into four full-width costs for the existing frozen/prune banks.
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
bool residual_member(const batch_plan& batch,const cut_plan& cut,uint64_t id) noexcept {
  return id<batch.tree.nodes.size()&&id!=batch.tree.nodes[size_t(cut.cut)].parent&&
    !(batch.enter[size_t(cut.cut)]<=batch.enter[size_t(id)]&&
      batch.enter[size_t(id)]<batch.leave[size_t(cut.cut)]);
}
bool expand_outside(const message& value,cost_row& out,meter& work) noexcept {
  if(!work.take())return false;
  if(!value.states||value.states>15||value.minimum==none)
    return fail(work.err,errc::invalid_graph,0,"RS local packed outside response is invalid");
  for(unsigned state=0;state<4;++state)
    if(!work.take()||!sum_cost(value.minimum,uint64_t(!(value.states&(1u<<state))),out.cost[state],work.err))return false;
  return true;
}
bool pack_outside(const cost_row& value,message& out,meter& work) noexcept {
  auto minimum=none;uint8_t states{};
  for(unsigned state=0;state<4;++state){
    if(!work.take())return false;
    const auto cost=value.cost[state];
    if(cost<minimum){minimum=cost;states=uint8_t(1u<<state);}
    else if(cost==minimum)states=uint8_t(states|(1u<<state));
  }
  if(minimum==none)return fail(work.err,errc::invalid_graph,0,"RS local outside response has no finite state");
  // Root D is itself a unit-edge transform, including the reference-UA
  // attachment. Check the full row; no arbitrary boundary is projected.
  for(unsigned state=0;state<4;++state){uint64_t exact{};
    if(!work.take()||!sum_cost(minimum,uint64_t(!(states&(1u<<state))),exact,work.err))return false;
    if(value.cost[state]!=exact)
      return fail(work.err,errc::invalid_graph,0,"RS local outside response is not a unit-edge message");
  }
  out={minimum,states};return true;
}
bool combine_outside(const message& left,const cost_row& right,message& out,meter& work) noexcept {
  cost_row full{};if(!expand_outside(left,full,work))return false;
  uint64_t joined[4]{};auto minimum=none;uint8_t states{};
  for(unsigned state=0;state<4;++state){
    if(!work.take()||!sum_cost(full.cost[state],right.cost[state],joined[state],work.err))return false;
    if(joined[state]<minimum){minimum=joined[state];states=uint8_t(1u<<state);}
    else if(joined[state]==minimum)states=uint8_t(states|(1u<<state));
  }
  // min_t(joined[t]+[a!=t]) is exactly minimum+[a not in states].
  // The old sixteen-state transform also checked joined[t]+1 for every t,
  // including losing colors. Preserve those overflow guards once per state.
  for(unsigned state=0;state<4;++state){uint64_t finite{};
    if(!work.take()||!sum_cost(joined[state],1,finite,work.err))return false;
  }
  if(minimum==none)return fail(work.err,errc::invalid_graph,0,"RS local outside response has no finite state");
  out={minimum,states};return true;
}
bool publish_outside(message* destination,const message& value,meter& work,
    rs_local_spr_score_metrics& report) noexcept {
  if(!work.take(2))return false;
  uint64_t copies{};
  if(!checked_add(report.batch.copy_bytes,sizeof(message),copies))
    return fail(work.err,errc::overflow,0,"RS local outside copy count overflows");
  ::new(static_cast<void*>(destination)) message{value};
  report.batch.copy_bytes=copies;return true;
}
}
bool prepare_outside(const batch_plan& batch,const cut_plan& cut,uint64_t offset,uint64_t columns,
    numeric_buffers rows,meter& work,rs_local_spr_score_metrics& report) noexcept {
  const auto& tree=cut.tree;const auto n=tree.nodes.size();uint64_t cells{};
  if(!columns||offset>cut.columns||columns>cut.columns-offset||columns>rows.stride||
     batch.enter.size()!=n||batch.leave.size()!=n||!batch.enter.data||!batch.leave.data||
     !checked_mul(n,rows.stride,cells)||cells>batch.outside.size()||!batch.outside.data||
     !cut.cut||cut.cut>=n||cut.patched.size()!=n)
    return fail(work.err,errc::invalid_graph,cut.cut,"RS local outside lease is invalid");
  const auto suppressed=tree.nodes[size_t(cut.cut)].parent;
  if(suppressed>=cut.cut||tree.nodes[0].parent!=none||batch.enter[0]!=0||batch.leave[0]!=n)
    return fail(work.err,errc::invalid_graph,cut.cut,"RS local outside root geometry is invalid");
  const auto& removed=tree.nodes[size_t(suppressed)];
  if(removed.child_count!=2||removed.children_begin>tree.children.size()||
     2>tree.children.size()-removed.children_begin)
    return fail(work.err,errc::invalid_graph,cut.cut,"RS local outside suppressed parent is invalid");
  const auto left=tree.children[size_t(removed.children_begin)],right=tree.children[size_t(removed.children_begin+1)];
  if((left!=cut.cut&&right!=cut.cut)||left==right)
    return fail(work.err,errc::invalid_graph,cut.cut,"RS local outside cut is not a child");
  const auto bridge=left==cut.cut?right:left,grand=removed.parent;
  if(bridge>=n||bridge<=suppressed||tree.nodes[size_t(bridge)].parent!=suppressed||
     (suppressed&&(grand>=suppressed)))
    return fail(work.err,errc::invalid_graph,cut.cut,"RS local outside bridge geometry is invalid");
  const auto root=suppressed?uint64_t{0}:bridge;
  const auto residual=[&](uint64_t id,uint64_t col) noexcept ->const cost_row& {
    return cut.patched[size_t(id)]?rows.prune[size_t(id*rows.stride+col)]:rows.frozen[size_t(id*rows.stride+col)];
  };
  for(uint64_t col=0;col<columns;++col){
    auto class_id=cut.first+offset+col;
    if(cut.indexed){
      if(class_id>=cut.global_classes.size())
        return fail(work.err,errc::invalid_graph,class_id,"RS local outside class map is unavailable");
      if(!work.take())return false;
      class_id=cut.global_classes[size_t(class_id)];
    }
    const auto* context=cut.context.row(class_id);
    if(!context)return fail(work.err,errc::invalid_graph,class_id,"RS local outside context row is unavailable");
    for(uint64_t id=0;id<n;++id){
      if(!work.take())return false;
      const auto& node=tree.nodes[size_t(id)];
      if(batch.enter[size_t(id)]>=batch.leave[size_t(id)]||batch.leave[size_t(id)]>n||
         (id&&(node.parent>=id||batch.enter[size_t(node.parent)]>=batch.enter[size_t(id)]||
           batch.leave[size_t(id)]>batch.leave[size_t(node.parent)])))
        return fail(work.err,errc::invalid_graph,id,"RS local outside rooted interval is invalid");
      if(!residual_member(batch,cut,id))continue;
      message value{};
      if(id==root){
        cost_row incoming{};
        for(unsigned state=0;state<4;++state)incoming.cost[state]=context->incoming[state];
        if(!add(report.reused_rows,1,work.err)||!pack_outside(incoming,value,work))return false;
      }else{
        auto parent=node.parent;if(parent==suppressed)parent=grand;
        if(parent>=id||!residual_member(batch,cut,parent))
          return fail(work.err,errc::invalid_graph,id,"RS local outside parent is not current");
        const auto& p=tree.nodes[size_t(parent)];
        if(p.child_count!=2||p.children_begin>tree.children.size()||2>tree.children.size()-p.children_begin)
          return fail(work.err,errc::invalid_graph,id,"RS local outside parent is not binary");
        auto a=tree.children[size_t(p.children_begin)],b=tree.children[size_t(p.children_begin+1)];
        if(a==suppressed)a=bridge;
        if(b==suppressed)b=bridge;
        if(a==b||(a!=id&&b!=id))return fail(work.err,errc::invalid_graph,id,"RS local outside residual edge is invalid");
        const auto other=a==id?b:a;
        if(other<=parent||!residual_member(batch,cut,other))
          return fail(work.err,errc::invalid_graph,id,"RS local outside sibling is not residual");
        if(!add(report.reused_rows,2,work.err)||
           !combine_outside(batch.outside[size_t(parent*rows.stride+col)],residual(other,col),value,work))return false;
      }
      if(!publish_outside(batch.outside.data+size_t(id*rows.stride+col),value,work,report)||
         !add(report.patched_cells,1,work.err))return false;
    }
  }
  return work.take(0);
}
bool target_prepared(const batch_plan& batch,const cut_plan& cut,uint64_t target,uint64_t column,
    numeric_buffers rows,uint64_t& weighted,meter& work,rs_local_spr_score_metrics& report) noexcept {
  if(column>=cut.columns||column<rows.offset||column-rows.offset>=rows.stride||
     !residual_member(batch,cut,target))
    return fail(work.err,errc::invalid_graph,target,"RS local prepared target lease is invalid");
  const auto col=column-rows.offset;
  const auto& f=rows.frozen[size_t(cut.cut*rows.stride+col)];
  const auto& m=cut.patched[size_t(target)]?rows.prune[size_t(target*rows.stride+col)]:rows.frozen[size_t(target*rows.stride+col)];
  const auto& packed=batch.outside[size_t(target*rows.stride+col)];
  if(!work.take()||!add(report.patched_cells,1,work.err)||!add(report.reused_rows,3,work.err))return false;
  // Preserve the old combine's checked F+M prefix, even for a losing color.
  uint64_t pair[4]{};
  for(unsigned state=0;state<4;++state)
    if(!work.take()||!sum_cost(f.cost[state],m.cost[state],pair[state],work.err))return false;
  cost_row h{};if(!expand_outside(packed,h,work))return false;
  auto best=none;
  for(unsigned state=0;state<4;++state){
    uint64_t value{};
    if(!work.take()||!sum_cost(pair[state],h.cost[state],value,work.err))return false;
    if(value<best)best=value;
  }
  if(best==none)return fail(work.err,errc::invalid_graph,target,"RS local prepared graft is infeasible");
  auto class_id=cut.first+column;
  if(cut.indexed){
    if(class_id>=cut.global_classes.size())return fail(work.err,errc::invalid_graph,class_id,"RS local prepared class map is unavailable");
    if(!work.take())return false;
    class_id=cut.global_classes[size_t(class_id)];
  }
  const auto* context=cut.context.row(class_id);
  if(!context)return fail(work.err,errc::invalid_graph,class_id,"RS local prepared context row is unavailable");
  if(!checked_mul(best,context->weight,weighted))
    return fail(work.err,errc::overflow,class_id,"RS local prepared weighted score overflows");
  return true;
}
namespace {
bool numeric_tile(const cut_plan& plan,uint64_t offset,uint64_t columns,numeric_buffers rows,
    ogi::span<uint64_t> totals,bool initialize,meter& work,rs_local_spr_score_metrics& report,
    uint64_t* completed_targets=nullptr) noexcept {
  if(totals.size()<plan.targets.size())return fail(work.err,errc::invalid_graph,0,"RS local target subtotal extent differs");
  rows.offset=offset;
  if(initialize)for(size_t i=0;i<plan.targets.size();++i){if(!work.take())return false;totals[i]=0;}
  if(!tile(plan,offset,columns,rows,work,report))return false;
  for(size_t target=0;target<plan.targets.size();++target){
    for(uint64_t col=0;col<columns;++col){
      uint64_t weighted{};
      if(!target_cost(plan,plan.targets[target],offset+col,rows,weighted,work,report))return false;
      if(!checked_add(totals[target],weighted,totals[target]))
        return fail(work.err,errc::overflow,plan.first+offset+col,"RS local SPR target total overflows");
    }
    if(completed_targets&&!add(*completed_targets,1,work.err))return false;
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
bool scratch_plan(uint64_t nodes,uint64_t width,size_t lanes,uint64_t targets,uint64_t& bytes,bool outside=false) noexcept {
  const auto bank=ogi::owned_object_array<lane>::allocation_bytes(lanes);
  uint64_t jobs{};bytes=0;
  if(!bank||!checked_mul(lanes,sizeof(job),jobs)||!charge(*bank,bytes)||!charge(jobs,bytes))return false;
  if(outside){
    const auto owners=ogi::owned_object_array<buffer<message>>::allocation_bytes(lanes);
    const auto views=ogi::owned_object_array<batch_plan>::allocation_bytes(lanes);
    if(!owners||!views||!charge(*owners,bytes)||!charge(*views,bytes))return false;
  }
  for(size_t i=0;i<lanes;++i){
    const auto stride=width/lanes+uint64_t(i<width%lanes);uint64_t cells{},compact{},plane{},raw{},totals{};
    if(!checked_mul(nodes,stride,cells)||!checked_mul(cells,sizeof(rs_context_detail::message),compact)||
       !checked_mul(cells,sizeof(cost_row),plane)||!checked_mul(stride,sizeof(cost_row),raw)||
       !checked_mul(targets,sizeof(uint64_t),totals)||compact>__SIZE_MAX__||plane>__SIZE_MAX__||
       raw>__SIZE_MAX__||totals>__SIZE_MAX__||!charge(compact,bytes)||!charge(raw,bytes)||
       !charge(plane,bytes)||!charge(plane,bytes)||!charge(totals,bytes)||
       (outside&&!charge(compact,bytes)))return false;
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
void* acquire_outside(void* opaque,size_t bytes) noexcept {
  auto& current=*static_cast<batch_scratch*>(opaque);
  return current.memory.allocate(bytes,current.allocation_error,true);
}
void release_outside(void* opaque,void* pointer) noexcept {
  static_cast<batch_scratch*>(opaque)->memory.deallocate(pointer);
}
struct batch_preparation {batch_scratch& storage;meter& work;};
bool preparation_token(context& owner,batch_preparation* batch) noexcept {
  return !batch||(batch->work.take()&&add(owner.report.planning_work,1,batch->work.err));
}
bool outside_metadata(batch_scratch& storage,error& err) noexcept {
  uint64_t owners{},views{},bytes{};
  if(!checked_mul(storage.outside.capacity(),sizeof(buffer<message>),owners)||
     !checked_mul(storage.views.capacity(),sizeof(batch_plan),views)||!checked_add(owners,views,bytes))
    return fail(err,errc::overflow,0,"RS local outside metadata capacity overflows");
  if(bytes>storage.metadata_capacity_bytes)storage.metadata_capacity_bytes=bytes;
  return true;
}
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
void batch_scratch::retire_lanes() noexcept {
  views.reset();outside.reset();nodes=width=0;
}
namespace {
bool prepare_context(context& owner,uint64_t node_count,uint64_t tile_width,error& err,
    uint64_t targets,batch_preparation* batch) noexcept {
  auto& lanes=owner.lanes;auto& jobs=owner.jobs;auto& scratch=owner.scratch;
  auto& nodes=owner.nodes;auto& width=owner.width;auto& target_capacity=owner.target_capacity;
  auto& jobs_live=owner.jobs_live;auto& runtime=owner.runtime;auto& report=owner.report;
  auto& allocation_error=owner.allocation_error;
  const auto wanted=targets?targets:node_count;
  if(lanes.size()&&nodes==node_count&&width==tile_width&&target_capacity>=wanted&&
     (targets||(lanes[0].totals.size()>=node_count&&jobs.size()>=lanes.size()))&&
     (!batch||(batch->storage.nodes==node_count&&batch->storage.width==tile_width&&
       batch->storage.outside.size()==lanes.size()&&batch->storage.views.capacity()>=lanes.size())))return true;
  owner.retire();if(batch)batch->storage.retire_lanes();
  const auto maximum=uint64_t(runtime.capacity)<tile_width?uint64_t(runtime.capacity):tile_width;
  size_t selected{};uint64_t expected{};const auto available=scratch.limit()-scratch.current();
  for(auto count=maximum;count>=2;--count){
    uint64_t required{};
    if(scratch_plan(node_count,tile_width,size_t(count),wanted,required,bool(batch))&&required<=available){selected=size_t(count);expected=required;break;}
  }
  if(!selected){report.serial_fallback=true;return true;}
  const auto before=scratch.current();
  struct observation {
    context& owner;uint64_t before;
    ~observation(){const auto used=owner.scratch.current()-before;
      if(used>owner.report.scratch_peak_bytes)owner.report.scratch_peak_bytes=used;}
  } observed{owner,before};
  allocation_error={};const auto allocated=lanes.try_allocate(selected,{&owner,acquire_lane,release_lane});
  if(!allocated){
    if(allocation_error.code!=errc::none)err=allocation_error;
    else fail(err,errc::overflow,selected,"RS local lane bank extent overflows");
    return false;
  }
  for(size_t i=0;i<selected;++i)if(!lanes.try_emplace_back(scratch))
    return fail(err,errc::invalid_graph,i,"RS local constructed lane prefix differs");
  if(batch){
    auto& storage=batch->storage;storage.allocation_error={};
    struct metadata_observation {
      batch_scratch& storage;error& err;
      ~metadata_observation(){
        error observation{};if(!outside_metadata(storage,observation)&&err.code==errc::none)err=observation;
      }
    } metadata{storage,err};
    const ogi::byte_callback_allocator allocator{&storage,acquire_outside,release_outside};
    if(!preparation_token(owner,batch))return false;
    const auto owners=storage.outside.try_allocate(selected,allocator);
    if(!owners){
      if(storage.allocation_error.code!=errc::none)err=storage.allocation_error;
      else fail(err,errc::overflow,selected,"RS local outside bank extent overflows");
      return false;
    }
    if(!preparation_token(owner,batch))return false;
    const auto views=storage.views.try_allocate(selected,allocator);
    if(!views){
      if(storage.allocation_error.code!=errc::none)err=storage.allocation_error;
      else fail(err,errc::overflow,selected,"RS local batch view bank extent overflows");
      return false;
    }
  }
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
    if(batch){
      auto& storage=batch->storage;
      if(!preparation_token(owner,batch))return false;
      const auto plane=storage.outside.try_emplace_back(scratch,true);
      if(!plane)return fail(err,errc::invalid_graph,i,"RS local outside owner prefix differs");
      if(!preparation_token(owner,batch)||!(*plane)->reserve(size_t(cells),err))return false;
    }
  }
  if(scratch.current()-before!=expected)return fail(err,errc::invalid_graph,expected,"RS local lane backing differs from admission");
  nodes=node_count;width=tile_width;target_capacity=wanted;
  if(batch){batch->storage.nodes=node_count;batch->storage.width=tile_width;}
  return true;
}
}
bool context::prepare(uint64_t node_count,uint64_t tile_width,error& err,uint64_t targets) noexcept {
  return prepare_context(*this,node_count,tile_width,err,targets,nullptr);
}
bool execute_tile(context* execution,const cut_plan& plan,numeric_buffers serial,buffer<uint64_t>& totals,
    meter& work,rs_local_spr_score_metrics& report,uint64_t* completed_targets) noexcept {
  const auto scalar=[&]() noexcept {
    const auto before=work.work;
    const bool computed=numeric_tile(plan,0,plan.columns,serial,{totals.data(),totals.size()},false,work,report,completed_targets);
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
  for(size_t target=0;target<plan.targets.size();++target){
    for(size_t i=0;i<active;++i){
      if(!absorb(work,1)||!add(runtime.reduction_work,1,work.err))return false;
      if(!checked_add(totals[target],c.lanes[i].totals[target],totals[target]))
        return fail(work.err,errc::overflow,plan.first,"RS local parallel weighted total overflows");
    }
    if(completed_targets&&!add(*completed_targets,1,work.err))return false;
  }
  if(!work.take(0)){runtime.cancelled=runtime.cancelled||work.cancelled;return false;}
  return true;
}
bool execute_batch(context* execution,const batch_plan& plan,numeric_buffers serial,buffer<uint64_t>& totals,
    batch_scratch& storage,meter& work,rs_local_spr_score_metrics& report,uint64_t* completed_targets) noexcept {
  auto& scratch=storage.memory;
  struct outside_capacity_observation {
    batch_scratch& storage;rs_local_spr_batch_metrics& report;error& problem;
    ~outside_capacity_observation(){
      uint64_t bytes{};
      bool valid=checked_mul(storage.serial.capacity(),sizeof(message),bytes);
      for(size_t i=0;i<storage.outside.size();++i){const auto& plane=storage.outside[i];uint64_t part{};
        valid=checked_mul(plane.capacity(),sizeof(message),part)&&checked_add(bytes,part,bytes)&&valid;}
      if(!valid){if(problem.code==errc::none)fail(problem,errc::overflow,0,"RS local outside capacity overflows");return;}
      if(bytes>report.outside_capacity_bytes)report.outside_capacity_bytes=bytes;
    }
  } outside_observed{storage,report.batch,work.err};
  struct batch_leases {
    context* owner;batch_scratch& storage;
    ~batch_leases(){if(owner)clear_borrows(*owner);storage.views.clear();}
  } leases{execution,storage};
  if(!plan.columns||!plan.target_count||plan.target_count>totals.size()||!totals.data()||
     !plan.cuts.size()||plan.cuts.size()>8||!plan.cuts.data)
    return fail(work.err,errc::invalid_graph,plan.first,"RS local batch execution needs active targets and columns");
  uint64_t serial_cells{};
  if(!checked_mul(plan.tree.nodes.size(),serial.stride,serial_cells)||serial_cells>__SIZE_MAX__)
    return fail(work.err,errc::overflow,plan.first,"RS local serial outside extent overflows");
  // A fresh/differently shaped B>1 bundle cannot reuse the old lane owners.
  // Retire them before acquiring serial H, rather than let unused old banks
  // deny a serial plane that the combined replacement would otherwise admit.
  if(execution&&execution->lanes.size()&&
     (storage.nodes!=plan.tree.nodes.size()||storage.width!=serial.stride||
      storage.outside.size()!=execution->lanes.size())){
    execution->retire();storage.retire_lanes();
  }
  if(serial_cells>storage.serial.capacity()){
    if(!work.take())return false;
    if(execution&&!add(execution->report.planning_work,1,work.err))return false;
    if(!storage.serial.reserve(size_t(serial_cells),work.err))return false;
  }
  const batch_plan serial_plan{plan.source,plan.context,plan.tree,plan.cuts,plan.first,plan.columns,
    plan.target_count,plan.global_classes,plan.indexed,plan.enter,plan.leave,
    {storage.serial.data(),storage.serial.capacity()}};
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
    const auto before=work.work,copies=report.batch.copy_bytes,targets_before=report.batch.target_rows;
    const bool computed=numeric_batch(serial_plan,0,plan.columns,serial,{totals.data(),totals.size()},false,work,report);
    scratch.note_copy(report.batch.copy_bytes-copies);
    bool complete_prefix=true;
    if(completed_targets){
      complete_prefix=report.batch.target_rows>=targets_before&&add(*completed_targets,report.batch.target_rows-targets_before,work.err);
      if(!complete_prefix&&work.err.code==errc::none)fail(work.err,errc::overflow,plan.first,"RS local target observation moved backwards");
    }
    if(!execution)return complete_prefix&&computed;
    auto& runtime=execution->report;if(!runtime.workers_used)runtime.workers_used=1;
    const auto cause=work.err;
    const bool counted=add(runtime.serial_tiles,1,work.err)&&add(runtime.kernel_work,work.work-before,work.err);
    runtime.cancelled=runtime.cancelled||work.cancelled;
    if(!counted||!complete_prefix)return false;
    if(!computed)work.err=cause;
    return computed;
  };
  if(!execution||!execution->runtime.prepared||plan.columns<2)return scalar();
  auto& c=*execution;auto& runtime=c.report;
  batch_preparation preparation{storage,work};
  const bool prepared=prepare_context(c,plan.tree.nodes.size(),serial.stride,work.err,plan.target_count,&preparation);
  const auto preparation_error=work.err;
  const bool observed=capacity();
  if(!prepared){work.err=preparation_error;return false;}
  if(!observed)return false;
  const auto active=c.lanes.size()<plan.columns?c.lanes.size():size_t(plan.columns);
  if(active<2)return scalar();
  if(!work.take()||!add(runtime.planning_work,1,work.err))return false;
  // Freeze once per lease, patch ancestors, then scan/prepare H once per cut.
  // Packed H costs at most16N+indexed: one geometry visit, full4 parent
  // expansion, four joined sums/overflow guards, and two-field publication.
  // Grafts cost15+indexed including full4 H expansion and subtotal store.
  uint64_t inside{},paths{},outside{},target{},per_class{},kernel{},controls{},initialization{},reduction{},metadata{},required{};
  const auto n=uint64_t(plan.tree.nodes.size()),t=plan.target_count,cut_count=uint64_t(plan.cuts.size());
  bool bounded=checked_mul(n,plan.indexed?14:13,inside);
  for(const auto& cut:plan.cuts) {
    if(!work.take()||!add(runtime.planning_work,1,work.err))return false;
    uint64_t part{};
    bounded=checked_mul(cut.path.size(),21,part)&&checked_add(paths,part,paths)&&bounded;
  }
  bounded=checked_mul(n,16,outside)&&checked_add(outside,uint64_t(plan.indexed),outside)&&
    checked_mul(cut_count,outside,outside)&&checked_mul(t,plan.indexed?16:15,target)&&
    checked_add(inside,paths,per_class)&&checked_add(per_class,outside,per_class)&&checked_add(per_class,target,per_class)&&
    checked_mul(plan.columns,per_class,kernel)&&checked_add(t,cut_count,controls)&&
    checked_mul(controls,active,initialization)&&checked_mul(t,active,reduction)&&
    checked_mul(active,3,metadata)&&checked_add(kernel,initialization,required)&&
    checked_add(required,reduction,required)&&checked_add(required,metadata,required)&&bounded;
  if(!bounded||work.work>work.limits.work.max_work||required>work.limits.work.max_work-work.work) {
    if(!add(runtime.serial_tail_tiles,1,work.err))return false;
    return scalar();
  }
  uint64_t offset{};
  for(size_t i=0;i<active;++i) {
    // One completed borrowed-view copy, one job construction, one receipt.
    if(!work.take()||!add(runtime.planning_work,1,work.err))return false;
    uint64_t copies{};
    if(!checked_add(report.batch.copy_bytes,sizeof(batch_plan),copies))
      return fail(work.err,errc::overflow,i,"RS local batch view copy count overflows");
    auto& plane=storage.outside[i];
    const auto view=storage.views.try_emplace_back(batch_plan{plan.source,plan.context,plan.tree,plan.cuts,
      plan.first,plan.columns,plan.target_count,plan.global_classes,plan.indexed,plan.enter,plan.leave,
      {plane.data(),plane.capacity()}});
    if(!view)return fail(work.err,errc::invalid_graph,i,"RS local batch view prefix differs");
    report.batch.copy_bytes=copies;scratch.note_copy(sizeof(batch_plan));
    if(!work.take()||!add(runtime.planning_work,1,work.err))return false;
    auto& current=c.lanes[i];current.plan=nullptr;current.batch=*view;current.offset=offset;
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
  for(uint64_t target_id=0;target_id<t;++target_id){
    for(size_t i=0;i<active;++i) {
      if(!absorb(work,1)||!add(runtime.reduction_work,1,work.err))return false;
      uint64_t total{},copies{};
      if(!checked_add(totals[size_t(target_id)],c.lanes[i].totals.data()[size_t(target_id)],total))
        return fail(work.err,errc::overflow,plan.first,"RS local batch parallel total overflows");
      if(!checked_add(report.batch.copy_bytes,sizeof(uint64_t),copies))
        return fail(work.err,errc::overflow,target_id,"RS local batch reduction copy count overflows");
      totals[size_t(target_id)]=total;report.batch.copy_bytes=copies;scratch.note_copy(sizeof(uint64_t));
    }
    if(completed_targets&&!add(*completed_targets,1,work.err))return false;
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
