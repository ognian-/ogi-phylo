#include "rs_conditional_reuse_internal.hpp"

namespace ogi_phylo::rs_conditional_chart_detail::compact {
namespace {
constexpr uint64_t none=__UINT64_MAX__,maximum_bytes=64u*1024u*1024u;
bool add(uint64_t& n,uint64_t x,error& err) noexcept {
  return checked_add(n,x,n)||fail(err,errc::overflow,0,"conditional reuse counter overflows");
}
bool allocation(uint64_t count,uint64_t item,uint64_t& total,error& err) noexcept {
  if(!count)return true;
  uint64_t bytes{};
  return (checked_mul(count,item,bytes)&&bytes<=__SIZE_MAX__&&checked_add(bytes,16,bytes)&&checked_add(total,bytes,total))||
    fail(err,errc::overflow,count,"conditional reuse geometry overflows");
}
bool append(buffer<uint64_t>& out,uint64_t value,memory_budget& memory,meter& work) noexcept {
  if(!work.take())return false;
  if(out.size()==out.capacity())return fail(work.err,errc::resource_limit,out.size(),"conditional reuse reserved bank is exhausted");
  if(!out.push(value,work.err))return false;
  memory.note_copy(sizeof(value));return true;
}
}
response_reuse::response_reuse(memory_budget& owner,memory_budget& scratch) noexcept
 :owner_{owner},scratch_{scratch},offsets_{owner,true},consumers_{owner,true},revisions_{owner,true},
  slots_{owner,true},pending_{owner,true},stamps_{owner,true},rows_{owner,true}{}
void response_reuse::clear() noexcept {
  offsets_=buffer<uint64_t>{owner_,true};consumers_=buffer<uint64_t>{owner_,true};
  revisions_=buffer<uint64_t>{owner_,true};slots_=buffer<uint64_t>{owner_,true};
  pending_=buffer<uint64_t>{owner_,true};stamps_=buffer<uint64_t>{owner_,true};rows_=buffer<message>{owner_,true};
  ready_=false;progress_.ready=false;progress_.cached_operations=0;progress_.capacity_bytes=0;progress_.charge_bytes=0;
}
bool response_reuse::initialize(uint64_t nodes,uint64_t classes,uint64_t width,
    ogi::span<const dependency> edges,ogi::span<const uint64_t> cacheable,meter& work) noexcept {
  if(progress_.requested)return fail(work.err,errc::invalid_graph,0,"conditional reuse initialized twice");
  progress_.requested=true;
  if(!work.take()||!nodes||nodes==none||!classes||!width||
     (edges.size()&&!edges.data)||(cacheable.size()&&!cacheable.data))
    return work.err.code!=errc::none?false:fail(work.err,errc::invalid_graph,0,"conditional reuse input is unavailable");
  nodes_=nodes;classes_=classes;width_=width;tiles_=classes/width+uint64_t(classes%width!=0);
  progress_.dependency_arcs=edges.size();progress_.classes=classes;
  uint64_t base{},per{},row_bytes{},stamp_bytes{};
  if(!allocation(nodes+1,sizeof(uint64_t),base,work.err)||!allocation(edges.size(),sizeof(uint64_t),base,work.err))return false;
  for(unsigned i=0;i<3;++i)if(!allocation(nodes,sizeof(uint64_t),base,work.err))return false;
  if(!checked_mul(classes,sizeof(message),row_bytes)||!checked_mul(tiles_,sizeof(uint64_t),stamp_bytes)||
     !checked_add(row_bytes,stamp_bytes,per)||!checked_add(base,32,base))
    return fail(work.err,errc::overflow,0,"conditional reuse row geometry overflows");
  const auto available=owner_.current()<=owner_.limit()?owner_.limit()-owner_.current():0;
  const auto bounded=available<maximum_bytes?available:maximum_bytes;
  uint64_t count=base<bounded?(bounded-base)/per:0;
  if(count>cacheable.size())count=cacheable.size();
  const auto fallback=[&]() noexcept {clear();progress_.fallback=true;return true;};
  if(!count)return fallback();
  uint64_t cells{},stamps{},payload{};
  if(!checked_mul(count,classes,cells)||!checked_mul(count,tiles_,stamps)||cells>__SIZE_MAX__||stamps>__SIZE_MAX__||
     !checked_mul(count,per,payload)||!checked_add(base,payload,payload))
    return fail(work.err,errc::overflow,count,"conditional reuse selected geometry overflows");
  const auto before=owner_.current();buffer<uint64_t> cursor{scratch_,true};error allocation_error{};
  // Only allocator/admission resource refusal selects the uncached compact
  // fallback. WORK/cancellation and all other errors retain their real cause.
  const auto reserve=[&](auto& bank,uint64_t extent) noexcept {
    if(!work.take())return false;
    if(bank.reserve(size_t(extent),allocation_error))return true;
    return false;
  };
  if(!reserve(offsets_,nodes+1)||!reserve(consumers_,edges.size())||!reserve(revisions_,nodes)||
     !reserve(slots_,nodes)||!reserve(pending_,nodes)||!reserve(stamps_,stamps)||!reserve(rows_,cells)||!reserve(cursor,nodes)){
    if(work.err.code!=errc::none){withdraw();return false;}
    if(allocation_error.code==errc::resource_limit)return fallback();
    work.err=allocation_error;withdraw();return false;
  }
  for(uint64_t n=0;n<=nodes;++n)if(!append(offsets_,0,owner_,work))return false;
  for(uint64_t n=0;n<nodes;++n){
    if(!append(revisions_,1,owner_,work)||!append(slots_,none,owner_,work)||!append(cursor,0,scratch_,work))return false;
  }
  for(size_t e=0;e<edges.size();++e)if(!append(consumers_,0,owner_,work))return false;
  for(const auto& edge:edges){
    if(!work.take(2))return false;
    if(edge.input>=edge.consumer||edge.consumer>=nodes)return fail(work.err,errc::invalid_graph,edge.input,"conditional reuse edge order is invalid");
    if(!add(offsets_[size_t(edge.input+1)],1,work.err))return false;
    owner_.note_copy(sizeof(uint64_t));
  }
  for(uint64_t n=0;n<nodes;++n){
    if(!work.take(2)||!add(offsets_[size_t(n+1)],offsets_[size_t(n)],work.err))return false;
    cursor[size_t(n)]=offsets_[size_t(n)];owner_.note_copy(sizeof(uint64_t));scratch_.note_copy(sizeof(uint64_t));
  }
  for(const auto& edge:edges){
    if(!work.take(3))return false;
    auto& at=cursor[size_t(edge.input)];
    if(at>=offsets_[size_t(edge.input+1)])return fail(work.err,errc::invalid_graph,at,"conditional reuse CSR extent differs");
    consumers_[size_t(at++)]=edge.consumer;owner_.note_copy(sizeof(uint64_t));scratch_.note_copy(sizeof(uint64_t));
  }
  uint64_t previous=none;
  for(uint64_t slot=0;slot<count;++slot){
    if(!work.take(2))return false;
    const auto op=cacheable[size_t(slot)];
    if(op>=nodes||(previous!=none&&op<=previous))return fail(work.err,errc::invalid_graph,op,"conditional reuse slots are not unique ordered operations");
    slots_[size_t(op)]=slot;previous=op;owner_.note_copy(sizeof(uint64_t));
  }
  for(uint64_t t=0;t<stamps;++t)if(!append(stamps_,0,owner_,work))return false;
  if(!work.take(0))return false;
  // Publish the pair only for a completed setup. Failed setup leaves both
  // unavailable (zero); provider/copy counters retain its actual spent prefix.
  progress_.cached_operations=count;progress_.capacity_bytes=payload;progress_.charge_bytes=owner_.current()-before;
  ready_=progress_.ready=true;return true;
}
bool response_reuse::invalidate(ogi::span<const uint64_t> changed,meter& work) noexcept {
  if(!ready_||changed.empty())return true;
  if(!work.take()||epoch_==none){withdraw();return work.err.code!=errc::none?false:
    fail(work.err,errc::overflow,0,"conditional reuse revision is exhausted");}
  ++epoch_;pending_.clear();
  const auto push=[&](uint64_t op) noexcept {
    if(!work.take()||op>=nodes_)return work.err.code!=errc::none?false:
      fail(work.err,errc::invalid_graph,op,"conditional reuse dirty root is unavailable");
    if(revisions_[size_t(op)]==epoch_)return true;
    if(!work.take()||!append(pending_,op,owner_,work)||!add(progress_.dirty_operations,1,work.err))return false;
    revisions_[size_t(op)]=epoch_;owner_.note_copy(sizeof(uint64_t));return true;
  };
  const bool ok=[&]() noexcept {
    for(const auto op:changed)if(!push(op))return false;
    while(!pending_.empty()){
      if(!work.take())return false;
      const auto op=pending_[pending_.size()-1];pending_.pop();
      if(!work.take(2))return false;
      for(uint64_t e=offsets_[size_t(op)];e<offsets_[size_t(op+1)];++e){
        if(!work.take()||!add(progress_.dirty_arcs,1,work.err)||!push(consumers_[size_t(e)]))return false;
      }
    }
    return work.take(0);
  }();
  if(!ok)withdraw();
  return ok;
}
bool response_reuse::lookup(uint64_t op,uint64_t first,uint64_t count,const message*& tile,meter& work) noexcept {
  tile=nullptr;if(!ready_)return true;
  if(!work.take())return false;
  if(op>=nodes_)return fail(work.err,errc::invalid_graph,op,"conditional reuse lookup operation is unavailable");
  // The existing evaluator also accepts bounded noncanonical partial tiles.
  // Those execute uncached and cannot publish a full-tile stamp.
  if(first>=classes_||!count||count>width_||count>classes_-first)
    return fail(work.err,errc::invalid_graph,first,"conditional reuse lookup tile is unavailable");
  if(first%width_||count!=(classes_-first<width_?classes_-first:width_))return true;
  const auto slot=slots_[size_t(op)];if(slot==none)return true;
  if(!work.take())return false;
  if(stamps_[size_t(slot*tiles_+first/width_)]==revisions_[size_t(op)])tile=rows_.data()+size_t(slot*classes_+first);
  else if(!add(progress_.miss_tiles,1,work.err))return false;
  return true;
}
bool response_reuse::read(const message* tile,uint64_t column,message& out,meter& work) noexcept {
  if(!ready_||!tile||column>=width_)return fail(work.err,errc::invalid_graph,column,"conditional reused row is unavailable");
  if(!work.take()||!add(progress_.reads,1,work.err))return false;
  out=tile[size_t(column)];return true;
}
bool response_reuse::stage(uint64_t op,uint64_t first,uint64_t column,const message& value,meter& work) noexcept {
  if(!ready_)return true;
  if(!work.take()||op>=nodes_||first>=classes_||column>=classes_-first)return work.err.code!=errc::none?false:
    fail(work.err,errc::invalid_graph,op,"conditional staged row is unavailable");
  const auto slot=slots_[size_t(op)];if(slot==none)return true;
  if(!value.states||value.states>15||value.minimum==none)return fail(work.err,errc::invalid_graph,op,"conditional staged message is invalid");
  if(!work.take()||!add(progress_.writes,1,work.err))return false;
  ::new(static_cast<void*>(rows_.data()+size_t(slot*classes_+first+column))) message{value};
  owner_.note_copy(sizeof(message));return true;
}
bool response_reuse::commit(ogi::span<const uint64_t> active,uint64_t first,uint64_t count,meter& work) noexcept {
  if(!ready_)return true;
  const bool ok=[&]() noexcept {
    if(!work.take(0))return false;
    if(first>=classes_||!count||count>width_||count>classes_-first)
      return fail(work.err,errc::invalid_graph,first,"conditional reuse commit tile is unavailable");
    if(first%width_||count!=(classes_-first<width_?classes_-first:width_))return true;
    for(const auto op:active){
      if(!work.take()||op>=nodes_)return work.err.code!=errc::none?false:
        fail(work.err,errc::invalid_graph,op,"conditional reuse commit operation is unavailable");
      const auto slot=slots_[size_t(op)];if(slot==none)continue;
      if(!work.take())return false;
      auto& stamp=stamps_[size_t(slot*tiles_+first/width_)];
      if(stamp==revisions_[size_t(op)])continue;
      if(!work.take()||!add(progress_.committed_tiles,1,work.err))return false;
      stamp=revisions_[size_t(op)];owner_.note_copy(sizeof(uint64_t));
    }
    return work.take(0);
  }();
  if(!ok)withdraw();
  return ok;
}
} // namespace ogi_phylo::rs_conditional_chart_detail::compact
