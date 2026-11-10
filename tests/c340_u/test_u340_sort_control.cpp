#include <ogi/fallible_sort_u64.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {
using u64=ogi::uint64_t;using usize=ogi::size_t;
constexpr usize maximum=12,event_limit=512;
constexpr unsigned unchanged_error=0x4157;
const char* stage="setup";
[[noreturn]] void failed(const char* expression,int line){
  fprintf(stderr,"U340 sort:%d %s stage=%s\n",line,expression,stage);abort();
}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
bool allocation_guard{};usize allocation_calls{},free_calls{},sort_calls{},comparison_cuts{},swap_cuts{};
struct problem {unsigned code{unchanged_error};usize offset{731};};
enum class reason {resource,cancel,preserve};
enum class event_kind : unsigned {comparison,before,after};
struct event {event_kind what{};u64 left{},right{};unsigned kind{};};
struct trace {
  u64 guarded[maximum+2]{},original[maximum]{},keys[maximum]{},last[maximum]{},pending[maximum]{},at_stop[maximum]{};
  usize size{},comparisons{},before{},after{},used{},fail_compare{},fail_swap{};
  usize sift{},extraction{},copied{},charged{};
  event events[event_limit]{};problem error{};reason why{reason::resource};
  bool descending{},stopped{},cancelled{},has_before{true},has_after{true},awaiting{};
  ogi::u64_sort_swap_kind pending_kind{};
  u64* range(){return guarded+1;}
};
struct comparison_context {trace* state{};unsigned tag{0x193a};};
struct control_context {trace* state{};unsigned tag{0x7e24};};
void unchanged(const u64* a,const u64* b,usize n){CHECK(!memcmp(a,b,n*sizeof(u64)));}
void permutation(const u64* a,const u64* b,usize n){
  for(usize i=0;i<n;++i){usize ac{},bc{};for(usize k=0;k<n;++k){ac+=a[k]==a[i];bc+=b[k]==a[i];}CHECK(ac==bc);}
}
void record(trace& s,event_kind what,u64 a=0,u64 b=0,unsigned kind=0){
  CHECK(!s.stopped&&s.used<event_limit);s.events[s.used++]={what,a,b,kind};
}
void reject(trace& s,usize at){
  memcpy(s.at_stop,s.range(),s.size*sizeof(u64));s.stopped=true;
  if(s.why==reason::resource)s.error={17,at};
  if(s.why==reason::cancel){s.cancelled=true;s.error={29,at};}
}
bool compare(void* opaque,u64 a,u64 b,int& order) noexcept {
  auto& c=*static_cast<comparison_context*>(opaque);CHECK(c.tag==0x193a&&c.state);auto& s=*c.state;
  record(s,event_kind::comparison,a,b);CHECK(!s.awaiting);
  if(s.has_after)unchanged(s.range(),s.last,s.size);
  ++s.comparisons;
  if(s.fail_compare&&s.comparisons==s.fail_compare){reject(s,s.comparisons);return false;}
  CHECK(a<s.size&&b<s.size);const auto x=s.keys[usize(a)],y=s.keys[usize(b)];
  order=x<y?-1:x>y?1:0;if(s.descending)order=-order;return true;
}
bool before(void* opaque,ogi::u64_sort_swap_kind kind) noexcept {
  auto& c=*static_cast<control_context*>(opaque);CHECK(c.tag==0x7e24&&c.state);auto& s=*c.state;
  CHECK(kind==ogi::u64_sort_swap_kind::sift||kind==ogi::u64_sort_swap_kind::extraction);
  record(s,event_kind::before,0,0,unsigned(kind));CHECK(!s.awaiting);
  if(s.has_after)unchanged(s.range(),s.last,s.size);
  ++s.before;
  // This is CALLER policy, not a hidden engine work/copy metric. Each attempted
  // admission costs one unit; completed writes are counted only in after().
  ++s.charged;
  if(s.fail_swap&&s.before==s.fail_swap){reject(s,s.before);return false;}
  memcpy(s.pending,s.range(),s.size*sizeof(u64));s.pending_kind=kind;s.awaiting=s.has_after;
  return true;
}
void after(void* opaque,ogi::u64_sort_swap_kind kind) noexcept {
  auto& c=*static_cast<control_context*>(opaque);CHECK(c.tag==0x7e24&&c.state);auto& s=*c.state;
  record(s,event_kind::after,0,0,unsigned(kind));
  if(s.has_before)CHECK(s.awaiting&&kind==s.pending_kind);
  const auto* old=s.has_before?s.pending:s.last;usize positions[2]{},changed{};
  for(usize i=0;i<s.size;++i)if(s.range()[i]!=old[i]){CHECK(changed<2);positions[changed++]=i;}
  // IDs are distinct even when their immutable external keys compare equal.
  // This checks a single completed transposition, not heap index choices.
  CHECK(changed==2&&s.range()[positions[0]]==old[positions[1]]&&s.range()[positions[1]]==old[positions[0]]);
  permutation(s.original,s.range(),s.size);++s.after;s.copied+=2*sizeof(u64);
  if(kind==ogi::u64_sort_swap_kind::sift)++s.sift;else {CHECK(kind==ogi::u64_sort_swap_kind::extraction);++s.extraction;}
  memcpy(s.last,s.range(),s.size*sizeof(u64));s.awaiting=false;
}
void setup(trace& s,const u64* ids,const u64* keys,usize n,bool descending=false){
  CHECK(n<=maximum);s.size=n;s.descending=descending;s.guarded[0]=0x123456789abcdef0ULL;s.guarded[n+1]=0xfedcba9876543210ULL;
  for(usize i=0;i<n;++i){s.original[i]=s.range()[i]=s.last[i]=ids[i];s.keys[i]=keys[i];}
}
bool invoke(trace& s,bool linked=true){
  comparison_context comparison{&s};control_context control{&s};const auto ac=allocation_calls,fc=free_calls;
  CHECK(!allocation_guard);allocation_guard=true;++sort_calls;
  const bool ok=linked?ogi::controlled_fallible_sort_u64(s.range(),s.size,compare,&comparison,
    {&control,s.has_before?before:nullptr,s.has_after?after:nullptr}):
    ogi::fallible_sort_u64(s.range(),s.size,compare,&comparison);
  allocation_guard=false;CHECK(allocation_calls==ac&&free_calls==fc);
  CHECK(s.guarded[0]==0x123456789abcdef0ULL&&s.guarded[s.size+1]==0xfedcba9876543210ULL);
  permutation(s.original,s.range(),s.size);
  if(!ok){CHECK(s.stopped&&!s.awaiting);unchanged(s.range(),s.at_stop,s.size);}
  else {CHECK(!s.stopped&&!s.cancelled&&!s.awaiting&&s.error.code==unchanged_error&&s.error.offset==731);
    for(usize i=1;i<s.size;++i){const auto a=s.keys[usize(s.range()[i-1])],b=s.keys[usize(s.range()[i])];CHECK(s.descending?a>=b:a<=b);}}
  if(s.has_before&&s.has_after){CHECK(s.before==s.after+usize(s.stopped&&s.fail_swap!=0));CHECK(s.copied==2*sizeof(u64)*s.after&&s.charged==s.before);}
  return ok;
}
bool forbidden_compare(void*,u64,u64,int&) noexcept {CHECK(false);return false;}
bool forbidden_before(void*,ogi::u64_sort_swap_kind) noexcept {CHECK(false);return false;}
void forbidden_after(void*,ogi::u64_sort_swap_kind) noexcept {CHECK(false);}
void small_and_modes(){
  stage="empty/singleton, no reads or callbacks";
  const ogi::fallible_sort_u64_control denied{nullptr,forbidden_before,forbidden_after};
  CHECK(!allocation_guard);allocation_guard=true;
  CHECK(ogi::controlled_fallible_sort_u64(nullptr,0,nullptr,nullptr,denied));
  CHECK(ogi::controlled_fallible_sort_u64(nullptr,1,nullptr,nullptr,denied));
  u64 one=0xffffffffffffffffULL;CHECK(ogi::controlled_fallible_sort_u64(&one,1,forbidden_compare,nullptr,denied)&&one==0xffffffffffffffffULL);
  allocation_guard=false;CHECK(!allocation_calls&&!free_calls);
  const u64 ids[]{0,1,2,3,4,5,6,7,8};
  const u64 corpus[][9]={{0,1,2,3,4,5,6,7,8},{8,7,6,5,4,3,2,1,0},
    {9,1,7,1,8,2,6,4,~u64{0}},{5,5,5,5,5,5,5,5,5}};
  for(const auto& keys:corpus)for(unsigned direction=0;direction<2;++direction)for(unsigned mode=0;mode<4;++mode){
    stage="ordered keys/permutation, optional independent contexts";trace s{};setup(s,ids,keys,9,direction!=0);
    s.has_before=(mode&1)!=0;s.has_after=(mode&2)!=0;CHECK(invoke(s));
    CHECK((s.has_before||!s.before)&&(s.has_after||!s.after));
  }
  stage="linked absent-hooks and old header-only API observe same comparison stream";
  trace old{},linked{};setup(old,ids,corpus[2],9);setup(linked,ids,corpus[2],9);
  old.has_before=old.has_after=linked.has_before=linked.has_after=false;
  CHECK(invoke(old,false)&&invoke(linked));CHECK(old.used==linked.used&&old.comparisons==linked.comparisons);
  unchanged(old.range(),linked.range(),9);
  for(usize i=0;i<old.used;++i)CHECK(old.events[i].what==linked.events[i].what&&old.events[i].left==linked.events[i].left&&old.events[i].right==linked.events[i].right);
}
void bounded_stops(){
  stage="observed bounded comparison and admission cutoffs";
  const u64 ids[]{0,1,2,3,4,5,6,7,8},keys[]{9,1,7,3,8,2,6,4,5};
  trace full{};setup(full,ids,keys,9);CHECK(invoke(full)&&full.comparisons>0&&full.comparisons<=128&&full.before>0&&full.before<=64&&full.sift&&full.extraction);
  usize denied_sift{},denied_extraction{};const reason reasons[]{reason::resource,reason::cancel,reason::preserve};
  for(const auto why:reasons){
    for(usize cut=1;cut<=full.comparisons;++cut){trace s{};setup(s,ids,keys,9);s.fail_compare=cut;s.why=why;
      CHECK(!invoke(s)&&s.comparisons==cut&&s.after<=full.after);++comparison_cuts;
      CHECK(s.used<=full.used);for(usize i=0;i<s.used;++i)CHECK(s.events[i].what==full.events[i].what&&s.events[i].left==full.events[i].left&&s.events[i].right==full.events[i].right&&s.events[i].kind==full.events[i].kind);
      CHECK(s.cancelled==(why==reason::cancel));if(why==reason::preserve)CHECK(s.error.code==unchanged_error&&s.error.offset==731);else CHECK(s.error.code==(why==reason::resource?17u:29u)&&s.error.offset==cut);
    }
    for(usize cut=1;cut<=full.before;++cut){trace s{};setup(s,ids,keys,9);s.fail_swap=cut;s.why=why;
      CHECK(!invoke(s)&&s.before==cut&&s.after+1==cut&&s.copied==2*sizeof(u64)*(cut-1));++swap_cuts;
      CHECK(s.events[s.used-1].what==event_kind::before);
      if(s.events[s.used-1].kind==unsigned(ogi::u64_sort_swap_kind::sift))++denied_sift;else ++denied_extraction;
      for(usize i=0;i<s.used;++i)CHECK(s.events[i].what==full.events[i].what&&s.events[i].left==full.events[i].left&&s.events[i].right==full.events[i].right&&s.events[i].kind==full.events[i].kind);
      CHECK(s.cancelled==(why==reason::cancel));if(why==reason::preserve)CHECK(s.error.code==unchanged_error&&s.error.offset==731);else CHECK(s.error.code==(why==reason::resource?17u:29u)&&s.error.offset==cut);
    }
  }
  CHECK(denied_sift&&denied_extraction);
  printf("U340 observed comparison_calls=%zu swap_admissions=%zu sift=%zu extraction=%zu comparison_cuts=%zu swap_cuts=%zu\n",full.comparisons,full.before,full.sift,full.extraction,comparison_cuts,swap_cuts);
}
}
extern "C" void* __real_malloc(ogi::size_t);
extern "C" void* __real_calloc(ogi::size_t,ogi::size_t);
extern "C" void* __real_realloc(void*,ogi::size_t);
extern "C" void __real_free(void*);
extern "C" void* __wrap_malloc(ogi::size_t n){if(allocation_guard){++allocation_calls;return nullptr;}return __real_malloc(n);}
extern "C" void* __wrap_calloc(ogi::size_t n,ogi::size_t w){if(allocation_guard){++allocation_calls;return nullptr;}return __real_calloc(n,w);}
extern "C" void* __wrap_realloc(void* p,ogi::size_t n){if(allocation_guard){++allocation_calls;return nullptr;}return __real_realloc(p,n);}
extern "C" void __wrap_free(void* p){if(allocation_guard)++free_calls;__real_free(p);}
int main(){small_and_modes();bounded_stops();CHECK(!allocation_calls&&!free_calls);
  printf("PASS U340 controlled-sort observed calls=%zu; order/permutation, synchronous distinct contexts, exact completed transpositions, immediate failures, allocation-free\n",sort_calls);}
