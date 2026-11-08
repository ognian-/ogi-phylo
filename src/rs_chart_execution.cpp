#include "rs_chart_execution_internal.hpp"
#include <ogi_phylo/sampling.hpp>
#include <ogi/atomic.hpp>

namespace ogi_phylo::rs_chart_execution_detail {
namespace {
bool add(uint64_t& destination,uint64_t amount,error& err) noexcept {
  return checked_add(destination,amount,destination)||
    fail(err,errc::overflow,0,"RS chart parallel accounting overflows");
}
// A worker has already consumed these gates. Account that actual work even
// when cancellation arrived while its bounded synchronous tile was running.
bool absorb(rs_envelope_detail::meter& work,uint64_t amount) noexcept {
  if(work.work>work.limits.work.max_work||amount>work.limits.work.max_work-work.work)
    return fail(work.err,errc::overflow,work.work,"RS chart admitted tile exceeded its work allowance");
  work.work+=amount;return true;
}
bool charge(uint64_t payload,uint64_t& sum) noexcept {
  return checked_add(payload,16,payload)&&checked_add(sum,payload,sum);
}
bool scratch_plan(uint64_t nodes,uint64_t width,size_t lanes,uint64_t& bytes) noexcept {
  const auto records=ogi::owned_object_array<lane>::allocation_bytes(lanes);
  bytes=0;uint64_t jobs{};
  if(!records||!checked_mul(lanes,sizeof(job),jobs)||jobs>__SIZE_MAX__||
     !charge(*records,bytes)||!charge(jobs,bytes))return false;
  for(size_t i=0;i<lanes;++i){
    const auto columns=width/lanes+uint64_t(i<width%lanes);uint64_t cells{},plane{},inside{};
    if(!checked_mul(nodes,columns,cells)||!checked_mul(cells,sizeof(rs_envelope_detail::message),plane)||
       !checked_mul(columns,sizeof(rs_envelope_detail::cost_row),inside)||plane>__SIZE_MAX__||inside>__SIZE_MAX__||
       !charge(plane,bytes)||!charge(inside,bytes))return false;
  }
  return true;
}
bool prepare(context& c,uint64_t nodes,uint64_t width,error& err) noexcept {
  if(c.lanes.size()&&c.nodes==nodes&&c.width==width)return true;
  c.retire();
  const auto maximum=uint64_t(c.limits.max_lanes)<width?uint64_t(c.limits.max_lanes):width;
  size_t selected{};uint64_t planned{};
  const auto remaining=c.query.limit()-c.query.current();
  for(uint64_t count=maximum;count>=2;--count){
    uint64_t candidate{};
    if(scratch_plan(nodes,width,size_t(count),candidate)&&candidate<=c.limits.max_scratch_bytes&&candidate<=remaining){
      selected=size_t(count);planned=candidate;break;
    }
  }
  if(!selected){c.report.serial_fallback=true;return true;}
  const auto before=c.query.current();
  const auto observe=[&]() noexcept {
    c.owned_bytes=c.query.current()-before;
    if(c.owned_bytes>c.report.scratch_peak_bytes)c.report.scratch_peak_bytes=c.owned_bytes;
  };
  c.allocation_error={};
  const auto allocated=c.lanes.try_allocate(selected,{&c,context::acquire,context::release});
  if(!allocated){
    if(c.allocation_error.code!=errc::none)err=c.allocation_error;
    else fail(err,allocated.error()==ogi::resource_errc::arithmetic_overflow?errc::overflow:errc::invalid_graph,
      selected,"RS chart parallel lane backing cannot be prepared");
    return false;
  }
  observe();
  for(size_t i=0;i<selected;++i)if(!c.lanes.try_emplace_back(c.query))
    return fail(err,errc::invalid_graph,i,"RS chart parallel constructed lane prefix differs");
  if(!c.jobs.resize(selected,err)){observe();return false;}
  observe();
  for(size_t i=0;i<selected;++i){
    auto& current=c.lanes[i];current.stride=width/selected+uint64_t(i<width%selected);uint64_t cells{};
    if(!checked_mul(nodes,current.stride,cells)||cells>__SIZE_MAX__)
      return fail(err,errc::overflow,0,"RS chart parallel lane extent overflows");
    if(!current.plane.resize(size_t(cells),err)){observe();return false;}
    observe();
    if(!current.inside.resize(size_t(current.stride),err)){observe();return false;}
    observe();
  }
  if(c.owned_bytes!=planned)return fail(err,errc::invalid_graph,0,"RS chart parallel scratch differs from its admission plan");
  c.nodes=nodes;c.width=width;return true;
}
bool geometry(const rs_envelope_detail::query& data,rs_envelope_detail::meter& work,
    uint64_t& per_class,bool& available) noexcept {
  if(!work.take())return false;
  uint64_t alternatives{};available=true;
  for(const auto& form:data.nodes){
    if(!work.take())return false;
    if(form.logical_leaf!=__UINT64_MAX__)continue;
    if(form.partitions_begin>data.partitions.size()||form.partition_count>data.partitions.size()-form.partitions_begin)
      return fail(work.err,errc::invalid_graph,0,"RS chart parallel partition extent is invalid");
    for(uint64_t p=0;p<form.partition_count;++p){
      if(!work.take())return false;
      const auto& partition=data.partitions[size_t(form.partitions_begin+p)];
      if(partition.slots_begin>data.slots.size()||partition.slot_count>data.slots.size()-partition.slots_begin)
        return fail(work.err,errc::invalid_graph,0,"RS chart parallel slot extent is invalid");
      for(uint64_t s=0;s<partition.slot_count;++s){
        if(!work.take())return false;
        if(available&&!checked_add(alternatives,data.slots[size_t(partition.slots_begin+s)].child_count,alternatives))available=false;
      }
    }
  }
  uint64_t alternatives_work{};
  available=available&&checked_mul(alternatives,4,alternatives_work)&&
    checked_add(data.nodes.size(),alternatives_work,per_class)&&checked_add(per_class,1,per_class);
  return work.take(0);
}
bool reduce(const rs_tree& observed,uint64_t class_id,const rs_envelope_detail::message& response,
    uint64_t& sum,error& err) noexcept {
  const auto* cls=observed.class_info(class_id);
  if(!cls||cls->reference>3||!cls->weight||!response.states||response.states>15||response.minimum==rs_envelope_infinity)
    return fail(err,errc::invalid_graph,class_id,"RS chart root response is invalid");
  uint64_t closed{},weighted{};
  return (checked_add(response.minimum,uint64_t(!(response.states&(1u<<cls->reference))),closed)&&
    checked_mul(closed,cls->weight,weighted)&&checked_add(sum,weighted,sum))||
    fail(err,errc::overflow,class_id,"RS chart weighted bound overflows");
}
} // namespace

void lane::run() noexcept {
  status=lane_status::running;work=cells=0;problem={};
  rs_envelope_limits limits{.work={limit},.retain_rows=false};bool cancelled{};
  rs_envelope_detail::meter meter{limits,work,cancelled,problem};
  const bool success=carrier->envelope_tile(*observed,*grammar,first,count,stride,plane,inside,meter,cells);
  status=success?lane_status::succeeded:lane_status::failed;
}
bool lane::serial(const rs_fold& carrier,const rs_tree& observed,const rs_envelope_detail::query& data,
    uint64_t first,uint64_t count,uint64_t stride,buffer<rs_envelope_detail::message>& plane,
    buffer<rs_envelope_detail::cost_row>& inside,rs_envelope_detail::meter& work,uint64_t& cells) noexcept {
  return carrier.envelope_tile(observed,data,first,count,stride,plane,inside,work,cells);
}
void job::run() noexcept {
  const auto running=ogi::atomic_fetch_add(active,uint64_t{1},ogi::memory_order::relaxed)+1;
  auto largest=ogi::atomic_load(peak,ogi::memory_order::relaxed);
  while(largest<running&&!ogi::atomic_compare_exchange_weak(peak,&largest,running,
      ogi::memory_order::relaxed,ogi::memory_order::relaxed)){}
  input->run();
  (void)ogi::atomic_fetch_sub(active,uint64_t{1},ogi::memory_order::relaxed);
}
void* context::acquire(void* opaque,size_t bytes) noexcept {
  auto& owner=*static_cast<context*>(opaque);
  return owner.query.allocate(bytes,owner.allocation_error,true);
}
void context::release(void* opaque,void* allocation) noexcept {
  static_cast<context*>(opaque)->query.deallocate(allocation);
}
context::~context(){retire();}
void context::retire() noexcept {
  lanes.reset();
  jobs=buffer<job>{query,true};nodes=width=owned_bytes=0;
}

bool pass(context& c,const rs_fold& carrier,const rs_tree& observed,const rs_envelope_detail::query& data,
    uint64_t root,uint64_t classes,uint64_t width,buffer<rs_envelope_detail::message>& serial_plane,
    buffer<rs_envelope_detail::cost_row>& serial_inside,rs_envelope_detail::meter& work,
    uint64_t& total,uint64_t& tiles,uint64_t& classes_completed,uint64_t& node_class_cells) noexcept {
  struct cancellation_observation {
    rs_chart_execution_metrics& report;const bool& cancelled;
    ~cancellation_observation(){report.cancelled=report.cancelled||cancelled;}
  } observed_cancel{c.report,work.cancelled};
  uint64_t cells{};
  if(!width||!checked_mul(data.nodes.size(),width,cells)||cells>__SIZE_MAX__||width>__SIZE_MAX__)
    return fail(work.err,errc::overflow,0,"RS chart class-tile extent overflows");
  if(!work.take()||!serial_plane.resize(size_t(cells),work.err)||!serial_inside.resize(size_t(width),work.err))return false;
  if(root>=data.nodes.size())return fail(work.err,errc::invalid_graph,root,"RS chart parallel root is invalid");
  const bool eligible=c.limits.max_lanes>1&&width>1;
  if(eligible&&!prepare(c,data.nodes.size(),width,work.err))return false;
  uint64_t per_class{};bool cost_available=false;
  if(eligible&&c.lanes.size()){
    const auto before=work.work;const bool ready=geometry(data,work,per_class,cost_available);
    if(!add(c.report.planning_work,work.work-before,work.err)||!ready)return false;
  }
  uint64_t sum{};
  for(uint64_t first=0;first<classes;){
    if(!work.take())return false;
    if(!add(tiles,1,work.err))return false;
    const auto count=classes-first<width?classes-first:width;
    const auto active=c.lanes.size()<count?c.lanes.size():size_t(count);
    uint64_t kernel{},reduction{},metadata{},required{};
    const bool parallel=active>=2&&cost_available&&checked_mul(per_class,count,kernel)&&
      checked_add(kernel,count,reduction)&&checked_mul(active,2,metadata)&&checked_add(reduction,metadata,required)&&
      work.work<=work.limits.work.max_work&&required<=work.limits.work.max_work-work.work;
    if(!parallel){
      if(!c.report.workers_used)c.report.workers_used=1;
      if(!add(c.report.serial_tiles,1,work.err))return false;
      if(active>=2){if(!add(c.report.serial_tail_tiles,1,work.err))return false;}
      const auto before=work.work;
      const bool computed=lane::serial(carrier,observed,data,first,count,width,serial_plane,serial_inside,work,node_class_cells);
      if(!add(c.report.kernel_work,work.work-before,work.err)||!computed)return false;
      for(uint64_t column=0;column<count;++column){
        const auto begin=work.work;if(!work.take())return false;
        if(!add(c.report.reduction_work,work.work-begin,work.err)||
           !reduce(observed,first+column,serial_plane[size_t(root*width+column)],sum,work.err)||
           !add(classes_completed,1,work.err))return false;
      }
    }else{
      // The immutable source/grammar lease ends after every accepted task has
      // joined/drained and reduction has consumed its private numerical rows.
      struct release_views {
        context& owner;
        ~release_views(){for(size_t i=0;i<owner.lanes.size();++i){
          auto& current=owner.lanes[i];current.carrier=nullptr;
          current.observed=nullptr;current.grammar=nullptr;
        }}
      } views{c};
      uint64_t begin=first;
      for(size_t i=0;i<active;++i){
        if(!work.take())return false;
        if(!add(c.report.planning_work,1,work.err))return false;
        auto& current=c.lanes[i];current.carrier=&carrier;current.observed=&observed;current.grammar=&data;
        current.first=begin;current.count=count/active+uint64_t(i<count%active);begin+=current.count;
        current.work=current.cells=0;current.problem={};current.status=lane_status::pending;
        if(!checked_mul(per_class,current.count,current.limit))
          return fail(work.err,errc::overflow,first,"RS chart admitted lane work overflows");
        c.jobs[i]={&current,&c.active,&c.peak};
      }
      if(!work.take(0))return false;
      const bool executed=c.executor.run_rs_chart_tiles(c.jobs.data(),active,c.report,work.err);
      const auto cause=work.err;
      if(c.peak>c.report.peak_active_jobs)c.report.peak_active_jobs=c.peak;
      bool accounted=true;
      // Every actual accepted kernel is observed after join, including work
      // from later independent lanes when an earlier lane/admission failed.
      for(size_t i=0;i<active;++i){
        auto& current=c.lanes[i];
        accounted=absorb(work,1)&&add(c.report.planning_work,1,work.err)&&accounted;
        accounted=absorb(work,current.work)&&add(c.report.kernel_work,current.work,work.err)&&
          add(node_class_cells,current.cells,work.err)&&accounted;
      }
      if(!accounted)return false;
      if(!executed){work.err=cause;if(c.report.cancelled)work.cancelled=true;return false;}
      if(!add(c.report.parallel_tiles,1,work.err))return false;
      if(active>c.report.lanes_peak)c.report.lanes_peak=active;
      for(size_t i=0;i<active;++i){const auto& current=c.lanes[i];
        for(uint64_t column=0;column<current.count;++column){
          if(!absorb(work,1)||!add(c.report.reduction_work,1,work.err)||
             !reduce(observed,current.first+column,current.plane[size_t(root*current.stride+column)],sum,work.err)||
             !add(classes_completed,1,work.err))return false;
        }
      }
      if(c.report.cancelled){
        work.cancelled=true;return fail(work.err,errc::resource_limit,work.work,"RS chart cancelled after bounded tile");
      }
      if(!work.take(0)){c.report.cancelled=true;return false;}
    }
    first+=count;
  }
  if(!work.take(0))return false;
  total=sum;return true;
}
} // namespace ogi_phylo::rs_chart_execution_detail
