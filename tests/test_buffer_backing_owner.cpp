// Independent C327 App adapter original. Only frozen public contracts and
// completed C326 baseline public interfaces/tests were used.
#include <ogi_phylo/base.hpp>
#include <pthread.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace allocation_refusal {
static pthread_t controller{};static bool ready{},armed{};
static size_t attempts{},hits{},request{};
}
extern "C" void* __real_malloc(size_t) noexcept;
extern "C" void* __wrap_malloc(size_t n) noexcept {
  using namespace allocation_refusal;
  if(__atomic_load_n(&ready,__ATOMIC_ACQUIRE)&&pthread_equal(pthread_self(),controller)&&armed){
    ++attempts;request=n;armed=false;++hits;errno=ENOMEM;return nullptr;
  }
  return __real_malloc(n);
}
namespace {
using namespace ogi_phylo;
constexpr uint64_t header=16,room=uint64_t{1}<<20;
const char* phase="setup";unsigned groups{},checks{};
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"C327 buffer original:%d %s phase=%s\n",__LINE__,#x,phase);abort();}}while(false)
uint64_t value(unsigned i) noexcept {return 1000003u+uint64_t(i)*17u;}
void values(buffer<uint64_t> const& b,unsigned n) noexcept {CHECK(b.size()==n);for(unsigned i=0;i<n;++i)CHECK(b[i]==value(i));}
void fill16(buffer<uint64_t>& b,error& e) noexcept {for(unsigned i=0;i<16;++i)CHECK(b.push(value(i),e));values(b,16);}
struct observed {uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
observed snapshot(memory_budget const& m) noexcept {return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(observed const& a,observed const& b) noexcept {return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
void initial_doubling_alias_and_exact_reserve() noexcept {
  phase="initial16/doubling, self-alias full growth and exact count reservation";++groups;
  memory_budget m{room};error e{};
  {
    buffer<uint64_t> b{m};fill16(b,e);const auto* first=b.data();
    CHECK(b.capacity()==16&&m.current()==16*8+header&&m.peak()==m.current()&&m.allocation_count()==1&&!m.tracked_copy_bytes()&&!m.scratch_current());
    CHECK(b.push(b[3],e)&&b.size()==17&&b.capacity()==32&&b.data()!=first&&b[16]==value(3));
    for(unsigned i=0;i<16;++i)CHECK(b[i]==value(i));
    CHECK(m.current()==32*8+header&&m.peak()==(16+32)*8+2*header&&m.allocation_count()==2&&m.tracked_copy_bytes()==16*8);
    const auto stable=snapshot(m);const auto* data=b.data();
    CHECK(b.reserve(31,e)&&b.data()==data&&b.capacity()==32&&same(stable,snapshot(m)));
    b.pop();values(b,16);b.clear();CHECK(b.empty()&&b.capacity()==32&&b.data()==data&&same(stable,snapshot(m)));
    CHECK(b.resize(5,e)&&b.size()==5&&b.capacity()==32);for(unsigned i=0;i<5;++i)CHECK(!b[i]);
    CHECK(same(stable,snapshot(m)));
  }CHECK(!m.current()&&!m.scratch_current());
  memory_budget exact{room};
  {buffer<uint64_t> b{exact};CHECK(b.reserve(3,e)&&b.capacity()==3&&b.empty()&&exact.current()==3*8+header);CHECK(b.resize(2,e));b[0]=19;b[1]=23;
    CHECK(b.reserve(7,e)&&b.capacity()==7&&b.size()==2&&b[0]==19&&b[1]==23&&exact.current()==7*8+header&&exact.peak()==(3+7)*8+2*header&&exact.tracked_copy_bytes()==2*8);
  }CHECK(!exact.current());
}
void actual_acquisition_refusal_and_retry() noexcept {
  phase="real controller malloc refusal stages nonempty alias growth and retries";++groups;
  memory_budget m{room};error e{};
  {
    buffer<uint64_t> b{m,true};fill16(b,e);const auto* data=b.data();const auto before=snapshot(m);
    allocation_refusal::attempts=allocation_refusal::hits=allocation_refusal::request=0;allocation_refusal::armed=true;
    const bool accepted=b.push(b[5],e);allocation_refusal::armed=false;
    CHECK(!accepted&&e.code==errc::resource_limit&&allocation_refusal::attempts==1&&allocation_refusal::hits==1&&allocation_refusal::request==32*8+header);
    CHECK(b.data()==data&&b.capacity()==16&&same(before,snapshot(m)));values(b,16);
    CHECK(b.push(b[5],e)&&b.size()==17&&b[16]==value(5)&&b.capacity()==32);
    for(unsigned i=0;i<16;++i)CHECK(b[i]==value(i));
    CHECK(m.current()==32*8+header&&m.scratch_current()==m.current()&&m.peak()==(16+32)*8+2*header&&m.scratch_peak()==m.peak()&&m.tracked_copy_bytes()==16*8&&m.allocation_count()==2);
    const auto held=snapshot(m);allocation_refusal::attempts=allocation_refusal::hits=0;allocation_refusal::armed=true;
    CHECK(b.reserve(32,e));allocation_refusal::armed=false;CHECK(!allocation_refusal::attempts&&!allocation_refusal::hits&&same(held,snapshot(m)));
    CHECK(!b.reserve(SIZE_MAX,e)&&e.code==errc::overflow&&same(held,snapshot(m))&&b.size()==17&&b[16]==value(5));
  }CHECK(!m.current()&&!m.scratch_current());
  buffer<uint64_t> unbound;CHECK(unbound.reserve(0,e));CHECK(!unbound.reserve(1,e)&&e.code==errc::overflow&&!unbound.data()&&!unbound.capacity());
}
void budget_overlap_refusal_and_scratch() noexcept {
  phase="budget checks include simultaneous old/new headers and scratch";++groups;
  constexpr uint64_t old=16*8+header,next=32*8+header;
  memory_budget m{old+next};error e{};
  {
    buffer<uint64_t> b{m,true};fill16(b,e);void* blocker=m.allocate(1,e);CHECK(blocker&&m.current()==old+1+header&&m.scratch_current()==old);
    const auto before=snapshot(m);const auto* p=b.data();CHECK(!b.push(b[7],e)&&e.code==errc::resource_limit&&b.data()==p&&b.capacity()==16&&same(before,snapshot(m)));values(b,16);
    m.deallocate(blocker);CHECK(m.current()==old&&m.scratch_current()==old);
    CHECK(b.push(b[7],e)&&b.size()==17&&b[16]==value(7)&&b.capacity()==32);
    CHECK(m.current()==next&&m.scratch_current()==next&&m.peak()==old+next&&m.scratch_peak()==old+next&&m.tracked_copy_bytes()==16*8&&m.allocation_count()==3);
  }CHECK(!m.current()&&!m.scratch_current());
}
struct defaulted {
  static inline unsigned constructions{};uint32_t value;
  defaulted() noexcept(false):value{71}{++constructions;}
};
struct push_only {uint32_t value;push_only()=delete;explicit push_only(uint32_t x) noexcept:value{x}{}};
static_assert(ogi::is_trivially_copyable_v<defaulted> && !noexcept(defaulted{}));
static_assert(ogi::is_trivially_copyable_v<push_only>);
void typed_policy_stays_local() noexcept {
  phase="trivial-copy contract permits nontrivial potentially-throwing default and deleted-default push type";++groups;
  memory_budget m{room};error e{};defaulted::constructions=0;
  {
    buffer<defaulted> b{m};CHECK(b.resize(3,e)&&defaulted::constructions==3);for(const auto& x:b)CHECK(x.value==71);
    b[1].value=99;CHECK(b.resize(1,e)&&b.resize(3,e)&&defaulted::constructions==5&&b[1].value==71&&b[2].value==71);
    const auto* p=b.data();b.clear();CHECK(b.resize(2,e)&&b.data()==p&&defaulted::constructions==7&&b[0].value==71&&b[1].value==71);
    buffer<push_only> only{m};CHECK(only.reserve(1,e)&&only.push(push_only{37},e));CHECK(only.push(only[0],e)&&only.capacity()==2&&only.size()==2&&only[0].value==37&&only[1].value==37);
  }CHECK(!m.current());
}
void moves_keep_the_original_budget_and_source_reuse() noexcept {
  phase="cross-budget overwrite/selfmove/move construction and retained source binding";++groups;
  memory_budget a{room},b{room};error e{};
  {
    buffer<uint64_t> source{a,true},destination{b};CHECK(source.resize(2,e)&&source.reserve(3,e));source[0]=19;source[1]=23;
    CHECK(destination.resize(5,e));const auto* p=source.data();const auto copies=a.tracked_copy_bytes(),allocations=a.allocation_count();
    CHECK(a.current()==3*8+header&&a.scratch_current()==a.current()&&b.current()==5*8+header);
    destination=static_cast<buffer<uint64_t>&&>(source);
    CHECK(!b.current()&&!b.scratch_current()&&destination.data()==p&&destination.size()==2&&destination.capacity()==3&&!source.data()&&!source.size()&&!source.capacity());
    CHECK(destination[0]==19&&destination[1]==23&&a.tracked_copy_bytes()==copies&&a.allocation_count()==allocations);
    const auto held=snapshot(a);destination=static_cast<buffer<uint64_t>&&>(destination);CHECK(destination.data()==p&&same(held,snapshot(a)));
    buffer<uint64_t> moved{static_cast<buffer<uint64_t>&&>(destination)};CHECK(moved.data()==p&&!destination.data()&&!destination.size()&&!destination.capacity());
    CHECK(source.push(91,e)&&source.size()==1&&source.capacity()==16&&source[0]==91&&source.data()!=p);
    CHECK(a.current()==(3+16)*8+2*header&&a.scratch_current()==a.current()&&!b.current()&&moved[0]==19&&moved[1]==23);
  }CHECK(!a.current()&&!a.scratch_current()&&!b.current()&&!b.scratch_current());
}
}
int main(){allocation_refusal::controller=pthread_self();__atomic_store_n(&allocation_refusal::ready,true,__ATOMIC_RELEASE);initial_doubling_alias_and_exact_reserve();actual_acquisition_refusal_and_retry();budget_overlap_refusal_and_scratch();typed_policy_stays_local();moves_keep_the_original_budget_and_source_reuse();CHECK(groups==5);printf("C327 App buffer byte-owner adapter PASS groups=%u checks=%u sizeof-u64-buffer=%zu; exact payload/header/scratch/copy/overlap, real refusal/retry, alias growth, typed initialization and persistent-budget moves\n",groups,checks,sizeof(buffer<uint64_t>));}
