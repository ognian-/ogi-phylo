#pragma once
#include "c332_u_common.hpp"
#include <ogi/owned_object_array.hpp>
namespace u332::owner_fence_detail {
struct provider;
struct history {unsigned live{},dead{},order[8]{};};
struct alignas(64) lane {
  history* events;unsigned ordinal;unsigned char payload[67]{};
  lane(history& h,unsigned id) noexcept:events{&h},ordinal{id}{++h.live;}
  ~lane() noexcept {U332_CHECK(events->live&&events->dead<8);events->order[events->dead++]=ordinal;--events->live;}
  lane(const lane&)=delete;lane(lane&&)=delete;lane& operator=(const lane&)=delete;lane& operator=(lane&&)=delete;
};
struct provider {
  history& events;bool active{true};uint64_t limit{},current{},peak{},attempts{},releases{};
  void* allocation{};void* raw{};uint64_t payload{};
};
inline void* acquire(void* context,ogi::size_t bytes) noexcept {
  auto& p=*static_cast<provider*>(context);U332_CHECK(p.active&&!p.allocation);++p.attempts;
  // This provider's explicitly declared legacy header policy charges16 bytes.
  const uint64_t charge=uint64_t(bytes)+16;if(charge>p.limit-p.current)return nullptr;
  p.allocation=malloc(size_t(bytes)+2);U332_CHECK(p.allocation);auto* base=static_cast<unsigned char*>(p.allocation);
  p.raw=base+(reinterpret_cast<uintptr_t>(base+1)%alignof(lane)?1:2);p.payload=bytes;
  p.current+=charge;if(p.current>p.peak)p.peak=p.current;return p.raw;
}
inline void release(void* context,void* raw) noexcept {
  auto& p=*static_cast<provider*>(context);U332_CHECK(p.active&&p.raw==raw&&!p.events.live&&p.current==p.payload+16);
  p.current=0;++p.releases;free(p.allocation);p.allocation=p.raw=nullptr;
}
inline void run() {
  phase="generic exact padded owner fence and every partial immovable prefix";
  using owner=ogi::owned_object_array<lane>;
  for(unsigned capacity=1;capacity<=4;++capacity)for(unsigned prefix=0;prefix<=capacity;++prefix) {
    history events{};const auto requested=owner::allocation_bytes(capacity);U332_CHECK(requested);
    const uint64_t exact=uint64_t(capacity)*sizeof(lane)+alignof(lane)-1+16;
    U332_CHECK(uint64_t(*requested)+16==exact);provider p{events};p.limit=exact-1;
    owner bank;U332_CHECK(!bank.try_allocate(capacity,{&p,acquire,release})&&!bank.size()&&!p.current&&!events.live);
    p.limit=exact;{
      // The facade object retires here; its provider remains live throughout.
      ogi::byte_callback_allocator temporary{&p,acquire,release};U332_CHECK(bank.try_allocate(capacity,temporary));
    }
    U332_CHECK(p.current==exact&&p.peak==exact&&bank.capacity()==capacity&&!bank.size());
    for(unsigned n=0;n<prefix;++n){auto made=bank.try_emplace_back(events,n);U332_CHECK(made&&reinterpret_cast<uintptr_t>(*made)%alignof(lane)==0);}
    U332_CHECK(bank.size()==prefix&&events.live==prefix);bank.reset();
    U332_CHECK(!p.current&&p.releases==1&&events.dead==prefix&&!events.live);
    for(unsigned n=0;n<prefix;++n)U332_CHECK(events.order[n]==prefix-1-n);p.active=false;
  }
  puts("C332 exact owner fence count*sizeof(lane)+alignment-1+16 all prefixes CURRENT=0");
}
}
namespace u332 {inline bool owner_fence_cases(){owner_fence_detail::run();return true;}}
