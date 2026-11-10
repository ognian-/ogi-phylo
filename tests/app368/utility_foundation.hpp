#pragma once
#include "utility_fixture.hpp"
namespace utility368 {
// Supplemental unchanged-foundation evidence. This deliberately uses a real
// policy refusal, never a forged producer count or private layout offset.
struct primitive_payload;
struct primitive_policy {static bool try_retain(primitive_payload*) noexcept;static void release(primitive_payload*) noexcept;};
using primitive_owner=ogi::intrusive_owner<primitive_payload,primitive_policy>;
struct primitive_payload {uint64_t refs{1};bool refuse{};unsigned value{};memory_budget* provider{};unsigned* destroyed{};};
inline bool primitive_policy::try_retain(primitive_payload* p) noexcept{return !p->refuse&&ogi::confined_ref_count_ops::try_retain(p->refs);}
inline void primitive_policy::release(primitive_payload* p) noexcept{if(ogi::confined_ref_count_ops::release_last(p->refs)){auto* provider=p->provider;auto* count=p->destroyed;p->~primitive_payload();++*count;provider->deallocate(p);}}
inline primitive_payload* allocate_primitive(memory_budget& memory,unsigned value,unsigned& destroyed){error e{};auto* p=memory.allocate(sizeof(primitive_payload),e);U368(p);return ::new(p)primitive_payload{1,false,value,&memory,&destroyed};}
inline void foundation_moves_and_refusal(){
 phase="unchanged one-pointer foundation: public move/share/refusal/partial acquire";
 static_assert(sizeof(primitive_owner)==sizeof(void*));memory_budget left_memory{4096},right_memory{4096};unsigned destroyed{};
 {
  primitive_owner left{},right{},destination{};left.reset_adopt(allocate_primitive(left_memory,17,destroyed));right.reset_adopt(allocate_primitive(right_memory,29,destroyed));
  U368(destination.try_share_from(left)&&left->refs==2);const auto before=observe(left_memory);primitive_owner moved{static_cast<primitive_owner&&>(destination)};U368(!destination&&moved.get()==left.get()&&left->refs==2);unchanged(left_memory,before);
  right->refuse=true;U368(!moved.try_share_from(right)&&moved.get()==left.get()&&left->refs==2&&right->refs==1);
  // Exactly the two-parent acquire law: left is acquired, right refuses, and
  // leaving the staging scope releases the one successful acquisition.
  {primitive_owner staged_left{},staged_right{};U368(staged_left.try_share_from(left)&&left->refs==3);U368(!staged_right.try_share_from(right)&&right->refs==1);}U368(left->refs==2&&right->refs==1);
  right->refuse=false;U368(moved.try_share_from(right)&&left->refs==1&&right->refs==2);left=static_cast<primitive_owner&&>(moved);U368(!moved&&left->value==29&&right->refs==2&&destroyed==1);
  auto* adopted=left.release();U368(!left&&adopted==right.get()&&right->refs==2);destination.reset_adopt(adopted);U368(destination.try_share_from(destination)&&right->refs==2);primitive_owner empty{};U368(destination.try_share_from(empty)&&!destination&&right->refs==1);right.clear();right.clear();U368(destroyed==2);
 }
 drained(left_memory);drained(right_memory);
}
} // namespace utility368
