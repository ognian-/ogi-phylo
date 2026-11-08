#include "owner_bank_fixture.hpp"
#include <ogi/owned_object_array.hpp>
#include <pthread.h>
using namespace owner_bank_test;
namespace allocation_observer {
// A fixed, allocation-free observer. Only coordinator ordinals choose refusal;
// every thread participates in the lifetime ledger. No caller stack, symbol,
// producer offset or representation is inspected.
constexpr size_t capacity=32768,requests_capacity=8192;
struct entry{void* pointer{};unsigned char state{};};
struct signature{size_t count{},bytes[requests_capacity]{};};
entry entries[capacity]{};signature requests{};
pthread_mutex_t mutex=PTHREAD_MUTEX_INITIALIZER;
pthread_t coordinator{};bool enabled{},recording{},hit{},overflow{},stopped{};
size_t refuse{},live{},cancel_after{},cancel_worker{},worker_visits{};ogi::stop_source* cancellation{};
void lock(){pthread_mutex_lock(&mutex);}void unlock(){pthread_mutex_unlock(&mutex);}
size_t slot(void* p){return (reinterpret_cast<uintptr_t>(p)>>4)&(capacity-1);}
void added(void* p){if(!p)return;auto at=slot(p);size_t tomb=capacity;
  for(size_t n=0;n<capacity;++n,at=(at+1)&(capacity-1)){auto& e=entries[at];if(e.state==2&&tomb==capacity)tomb=at;
    if(e.state==0){auto& out=entries[tomb==capacity?at:tomb];out={p,1};++live;return;}}
  if(tomb!=capacity){entries[tomb]={p,1};++live;}else overflow=true;}
void removed(void* p){if(!p)return;auto at=slot(p);for(size_t n=0;n<capacity;++n,at=(at+1)&(capacity-1)){
  auto& e=entries[at];if(!e.state)return;if(e.state==1&&e.pointer==p){e.state=2;--live;return;}}}
void start(size_t ordinal=0,ogi::stop_source* stop=nullptr,size_t after=0,size_t worker=1){lock();memset(entries,0,sizeof entries);requests={};
  coordinator=pthread_self();refuse=ordinal;live=worker_visits=0;hit=overflow=stopped=false;cancellation=stop;cancel_after=after;cancel_worker=worker;recording=true;__atomic_store_n(&enabled,true,__ATOMIC_RELEASE);unlock();}
void end_requests(){lock();recording=false;cancellation=nullptr;unlock();}
void finish(){lock();const auto remaining=live;const auto exceeded=overflow;__atomic_store_n(&enabled,false,__ATOMIC_RELEASE);unlock();OB_CHECK(remaining==0&&!exceeded);}
}
extern "C" void* __real_malloc(size_t);
extern "C" void __real_free(void*);
extern "C" void* __wrap_malloc(size_t bytes){using namespace allocation_observer;
  if(!__atomic_load_n(&enabled,__ATOMIC_ACQUIRE))return __real_malloc(bytes);
  bool deny=false;ogi::stop_source* stop{};lock();
  if(recording&&pthread_equal(coordinator,pthread_self())){const auto ordinal=++requests.count;
    if(ordinal<=requests_capacity)requests.bytes[ordinal-1]=bytes;else overflow=true;
    if(ordinal==refuse){deny=true;hit=true;}}
  else if(recording&&cancellation&&!stopped&&requests.count>=cancel_after&&++worker_visits==cancel_worker){stopped=true;stop=cancellation;}
  unlock();if(stop)stop->request_stop();void* out=deny?nullptr:__real_malloc(bytes);
  lock();added(out);unlock();return out;
}
extern "C" void __wrap_free(void* p){using namespace allocation_observer;
  if(__atomic_load_n(&enabled,__ATOMIC_ACQUIRE)){lock();removed(p);unlock();}__real_free(p);}
namespace {
enum class workflow{scan,evaluation,fitch};
struct observation{bool completed{},hit{},cancelled{},stop_requested{};size_t calls{};uint64_t constructed{},attempted{},submitted{},failed{},cancelled_jobs{},baseline{},alternatives{},controller_peak{};errc problem{};};
observation run(const files& f,workflow kind,uint64_t controller=16*mib,size_t refuse=0,size_t cancel_after=0,size_t cancel_worker=1){
  observation seen{};memory_budget main{64*mib},scratch{16*mib};error e{};ogi::stop_source stop{};
  {auto o=options(4);o.controller_bytes=controller;o.cancellation=stop.get_token();
    if(kind==workflow::fitch){o.fitch_generate_lanes=2;o.fitch_verify_lanes=4;o.emission=fitch_emission::transition_journal;}
    larch3::workspace w{main,o};inputs h{};
    if(!open_builder(w,f.base,h,e)){OB_CHECK(false);return seen;}
    larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report previous{};
    if(!w.publish_merger_prepared("prior",h.merger,prior,previous,e)){OB_CHECK(false);return seen;}
    const auto* input=w.graph_view(h.base,e);const auto* old=w.graph_view(prior,e);
    if(!input||!old){OB_CHECK(false);return seen;}fitch_test::frozen source{*input},preserved{*old};
    const auto current=main.current(),reserved=w.reserved_bytes(),objects=w.object_count();
    larch3::resident_merger_auto_best_report detail{};larch3::resident_merger_auto_rounds_report round{};
    allocation_observer::start(refuse,cancel_after?&stop:nullptr,cancel_after,cancel_worker);
    auto p=rounds(kind==workflow::scan?4:1,kind==workflow::evaluation?4:1);
    p.radii.max_stages=cancel_after?3:1;p.radii.refresh_whole=bool(cancel_after);p.radii.scoring.max_moves=1;
    seen.completed=w.collect_merger_auto_rounds(h.merger,12,1,p,round,e);detail=round.last.last;drained(round);
    allocation_observer::end_requests();seen.calls=allocation_observer::requests.count;seen.hit=allocation_observer::hit;seen.stop_requested=allocation_observer::stopped;seen.problem=e.code;
    seen.baseline=detail.common.baseline_added;seen.alternatives=detail.common.alternatives_added;seen.controller_peak=detail.common.controller.peak_bytes;
    if(kind==workflow::scan){const auto& p=detail.parallel;seen.constructed=p.working.owners;seen.attempted=p.attempted_scans;seen.submitted=p.submitted;seen.failed=p.failed;seen.cancelled_jobs=p.cancelled;seen.cancelled=detail.common.cancelled;}
    if(kind==workflow::evaluation){const auto& p=detail.evaluation_waves;seen.constructed=p.working.owners;seen.attempted=p.attempted;seen.submitted=p.submitted;seen.failed=p.failed;seen.cancelled_jobs=p.cancelled;seen.cancelled=detail.common.cancelled;}
    if(kind==workflow::fitch){const auto& p=detail.generation;seen.constructed=p.scoring.owners;seen.attempted=p.attempted;seen.submitted=p.last.submitted;seen.failed=p.last.failed;seen.cancelled_jobs=p.last.cancelled_lanes;seen.cancelled=round.initial.cancelled||detail.common.cancelled;}
    OB_CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==objects&&immutable(source,*input)&&immutable(preserved,*old));
    if(refuse)OB_CHECK(seen.hit&&!seen.completed&&seen.problem==errc::resource_limit);
    if(cancel_after&&seen.stop_requested)OB_CHECK(!seen.completed&&(seen.problem==errc::unsupported||seen.cancelled||seen.cancelled_jobs));
    larch3::merger_stats state{};OB_CHECK(w.inspect_merger(h.merger,state,e)&&state.phase==larch3::merger_phase::ready);
    // Preserve the previously published immutable object through the failed
    // request; publish and validate the honest surviving complete prefix too.
    larch3::object_handle out{};if(cancel_after){
      // The caller's token remains stopped: inspect the already published
      // artifact, then clear all owners without another cancellable query.
      ac::projection base{};for(auto arc:ac::base)base.add(arc);base.finish();
      OB_CHECK(ac::science(*old,base)&&validate_semantics(*old,{.memory=&scratch},e)&&immutable(preserved,*old));
    }else if(!publish(w,h,out,e)){OB_CHECK(false);}else {
      const auto* result=w.graph_view(out,e);OB_CHECK(result&&validate_semantics(*result,{.memory=&scratch},e)&&validate_semantics_dense(*result,{.memory=&scratch},e));
      if(result&&seen.completed)OB_CHECK(ac::science(*result,wr::fixed_expected(1)));
      if(result&&!seen.completed&&!seen.alternatives){if(seen.baseline)OB_CHECK(ac::science(*result,ac::prefix(0)));else OB_CHECK(larch3_test::same_graph(*old,*result));}
      OB_CHECK(immutable(preserved,*old));}
    w.clear();OB_CHECK(!main.current());
  }OB_CHECK(!main.current()&&!scratch.current());allocation_observer::finish();return seen;
}
bool padded(size_t bytes){return bytes>=23&&(bytes&7)==7;}
// The published contract fixes allocation structure/order (3/1/3) and padded
// charging. A burst is observed at the real public malloc boundary; no element
// size or alignment is reconstructed from a private producer type.
size_t locate(const files& f,workflow kind,const allocation_observer::signature& s,size_t width){size_t found{},matches{};
  for(size_t i=0;i+width<=s.count;++i){bool match=true;for(size_t n=0;n<width;++n)match&=padded(s.bytes[i+n]);
    if(match){
      printf("C331 padded candidate workflow=%u first=%zu width=%zu charge=%zu\n",unsigned(kind),i+1,width,s.bytes[i]);
      // Odd-length strings can share this residue. The bank has a public
      // attempted-wave prefix before its first lane exists.
      if(kind==workflow::evaluation){const auto trial=run(f,kind,16*mib,i+1);
        printf("C331 candidate prefix ordinal=%zu owners=%llu attempted=%llu submitted=%llu baseline=%llu\n",i+1,(unsigned long long)trial.constructed,(unsigned long long)trial.attempted,(unsigned long long)trial.submitted,(unsigned long long)trial.baseline);
        if(trial.attempted!=1||trial.constructed||trial.submitted||trial.baseline)continue;}
      else {bool prefix=true;for(size_t bank=0;bank<width;++bank){const auto trial=run(f,kind,16*mib,i+1+bank);
          printf("C331 candidate prefix ordinal=%zu owners=%llu attempted=%llu submitted=%llu baseline=%llu\n",i+1+bank,(unsigned long long)trial.constructed,(unsigned long long)trial.attempted,(unsigned long long)trial.submitted,(unsigned long long)trial.baseline);
          prefix&=trial.constructed==(bank?4u:0u)&&!trial.attempted&&!trial.submitted&&!trial.alternatives&&!trial.baseline;}
        if(!prefix)continue;}
      found=i+1;++matches;}}
  OB_CHECK(matches==1);return matches==1?found:0;
}
bool reached(const allocation_observer::signature& original,size_t ordinal){const auto& actual=allocation_observer::requests;
  if(actual.count<ordinal)return false;for(size_t i=0;i<ordinal;++i)if(actual.bytes[i]!=original.bytes[i])return false;return true;}
void exercise(const files& f,workflow kind,size_t width){const auto good=run(f,kind);OB_REQUIRE(good.completed);
  const auto original=allocation_observer::requests;const auto first=locate(f,kind,original,width);OB_REQUIRE(first);
  OB_CHECK(first+width-1<=original.count);
  for(size_t bank=0;bank<width;++bank){const auto denied=run(f,kind,16*mib,first+bank);
    OB_CHECK(denied.hit&&!denied.completed&&!denied.submitted&&!denied.alternatives);
    // Budget descriptors are constructed only after their first acquisition;
    // records/WORK prefixes fail after that complete descriptor prefix exists.
    OB_CHECK(denied.constructed==(bank?4u:0u));}
  uint64_t previous_boundary{};bool previous_exact{};size_t genuine_boundaries{};
  for(size_t bank=0;bank<width;++bank){const auto ordinal=first+bank;uint64_t low=0,high=16*mib;
    while(low+1<high){const auto middle=low+(high-low)/2;run(f,kind,middle);if(reached(original,ordinal))high=middle;else low=middle;}
    run(f,kind,high);OB_CHECK(reached(original,ordinal));const auto enough=allocation_observer::requests.bytes[ordinal-1];
    run(f,kind,high-1);OB_CHECK(!reached(original,ordinal));
    const bool exact=allocation_observer::requests.count==ordinal-1&&reached(original,ordinal-1);
    genuine_boundaries+=exact;
    OB_CHECK(enough==original.bytes[ordinal-1]&&padded(enough));
    // Earlier controller peaks may dominate a small bank's minimum cap.
    // Claim an exact bank fence only when cap-1 reaches its immediate prefix.
    if(bank&&exact&&previous_exact)OB_CHECK(high==previous_boundary+enough);
    previous_boundary=high;previous_exact=exact;
    printf("C331 actual padded acquisition workflow=%u bank=%zu ordinal=%zu malloc_charge=%zu controller_boundary=%llu exact_bank_fence=%u\n",unsigned(kind),bank,ordinal,enough,static_cast<unsigned long long>(high),unsigned(exact));}
  printf("C331 controller boundary scope workflow=%u isolated_bank_fences=%zu earlier_peak_may_dominate_all=%u\n",unsigned(kind),genuine_boundaries,unsigned(!genuine_boundaries));
  // Locate cancellation after accepted work using allocator events and public
  // submission reports. Preparatory jobs can allocate before a bank's first
  // kernel; their cancellation does not satisfy this assertion.
  bool cancelled_after_submission{};
  for(size_t visit=1;visit<=256&&!cancelled_after_submission;++visit){
    const auto cancelled=run(f,kind,16*mib,0,first+width-1,visit);
    if(!cancelled.stop_requested){OB_CHECK(false);break;}
    cancelled_after_submission=!cancelled.completed&&cancelled.submitted>0;
  }
  OB_CHECK(cancelled_after_submission);
}
// The public owner's local cap is exact even when a workspace's earlier
// controller peak hides every later worker-bank acquisition threshold.
struct aligned_history{unsigned live{},dead{},ended[4]{};};
struct alignas(64) aligned_descriptor{
  aligned_history* history;unsigned id;
  aligned_descriptor(aligned_history& h,unsigned i) noexcept:history{&h},id{i}{++h.live;}
  ~aligned_descriptor() noexcept{history->ended[history->dead++]=id;--history->live;}
  aligned_descriptor(const aligned_descriptor&)=delete;aligned_descriptor(aligned_descriptor&&)=delete;
};
struct local_provider{memory_budget& budget;error problem{};size_t requested{},attempts{};
  static void* acquire(void* context,size_t bytes) noexcept{auto& p=*static_cast<local_provider*>(context);p.requested=bytes;++p.attempts;return p.budget.allocate(bytes,p.problem);}
  static void release(void* context,void* pointer) noexcept{static_cast<local_provider*>(context)->budget.deallocate(pointer);}
};
void exact_local_padding(){using array=ogi::owned_object_array<aligned_descriptor>;
  constexpr size_t count=4,request=count*sizeof(aligned_descriptor)+alignof(aligned_descriptor)-1,charge=request+16;
  const auto planned=array::allocation_bytes(count);OB_REQUIRE(planned&&planned.value()==request);
  {memory_budget small{charge-1};local_provider provider{small};array bank{};
    const auto result=bank.try_allocate(count,{&provider,local_provider::acquire,local_provider::release});
    OB_CHECK(!result&&result.error()==ogi::resource_errc::capacity_exhausted&&provider.problem.code==errc::resource_limit&&
      provider.requested==request&&provider.attempts==1&&!small.current()&&!small.allocation_count()&&!bank.capacity());}
  {memory_budget exact{charge};local_provider provider{exact};aligned_history history{};array bank{};
    OB_REQUIRE(bank.try_allocate(count,{&provider,local_provider::acquire,local_provider::release}));
    OB_CHECK(provider.requested==request&&exact.current()==charge&&exact.peak()==charge&&exact.allocation_count()==1);
    for(unsigned i=0;i<count;++i)OB_REQUIRE(bank.try_emplace_back(history,i));
    OB_CHECK(reinterpret_cast<uintptr_t>(bank.data())%alignof(aligned_descriptor)==0&&history.live==count);
    bank.clear();for(unsigned i=0;i<count;++i)OB_CHECK(history.ended[i]==count-1-i);
    OB_CHECK(!history.live&&history.dead==count&&exact.current()==charge);bank.reset();OB_CHECK(!exact.current());}
  printf("C331 exact local owner padding count=%zu alignment=%zu request=%zu header=16 charge=%zu cap_minus_one_refused=1\n",count,alignof(aligned_descriptor),request,charge);
}
}
int main(){files f{};if(!f.good)return 1;exact_local_padding();exercise(f,workflow::scan,3);exercise(f,workflow::evaluation,1);exercise(f,workflow::fitch,3);
  if(!failures)puts("C331 seven actual bank refusals, observed controller scope, exact local padding, postsubmission cancellation and lifetime drainage pass");return failures?1:0;}
