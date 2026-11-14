#include "rs_local_scaffold_retention_internal.hpp"

namespace ogi_phylo::rs_local_scaffold_detail {
namespace {
bool copy_key(buffer<uint64_t>& out,ogi::span<const uint64_t> key,memory_budget& memory,
    rs_context_detail::meter& work) noexcept {
  if(key.empty()||!key.data)return fail(work.err,errc::invalid_graph,0,"scaffold descriptor key is empty");
  if(!work.take()||!out.reserve(key.size(),work.err))return false;
  for(const auto word:key){if(!work.take()||!out.push(word,work.err))return false;memory.note_copy(sizeof(word));}
  return true;
}
void move_descriptor(descriptor& out,descriptor&& in,memory_budget& memory) noexcept {
  out.key=static_cast<buffer<uint64_t>&&>(in.key);out.existing=in.existing;out.candidate=in.candidate;out.target=in.target;out.value=in.value;
  memory.note_copy(3*sizeof(uint64_t)+sizeof(score));
}
}
descriptor_bank::descriptor_bank(memory_budget& memory,uint64_t cap) noexcept
  :memory_{memory},rows{descriptor{memory},descriptor{memory},descriptor{memory},descriptor{memory},
    descriptor{memory},descriptor{memory},descriptor{memory},descriptor{memory}},limit{cap}{}
bool descriptor_bank::wants(score value) const noexcept {
  return count<limit||(count&&value.total<rows[0].value.total);
}
bool descriptor_bank::install(uint64_t slot,descriptor&& staged,rs_context_detail::meter& work) noexcept {
  // Each move transfers one owned key and five scalar metadata fields.
  const bool first=slot&&staged.value.total<rows[0].value.total;
  if(!work.take(first?24:6))return false;
  move_descriptor(rows[size_t(slot)],static_cast<descriptor&&>(staged),memory_);
  if(first){descriptor old{memory_};move_descriptor(old,static_cast<descriptor&&>(rows[0]),memory_);
    move_descriptor(rows[0],static_cast<descriptor&&>(rows[size_t(slot)]),memory_);
    move_descriptor(rows[size_t(slot)],static_cast<descriptor&&>(old),memory_);}
  return true;
}
bool descriptor_bank::existing(ogi::span<const uint64_t> key,score value,uint64_t slot,
    rs_context_detail::meter& work) noexcept {
  if(!limit||limit>8||count>=limit||slot!=count)
    return fail(work.err,errc::invalid_graph,slot,"scaffold descriptor basis is invalid");
  descriptor staged{memory_};if(!copy_key(staged.key,key,memory_,work))return false;
  if(!work.take(4))return false;
  staged.existing=slot;staged.value=value;
  memory_.note_copy(sizeof(uint64_t)+sizeof(score));
  if(!install(count,static_cast<descriptor&&>(staged),work))return false;
  ++count;memory_.note_copy(sizeof(count));return true;
}
bool descriptor_bank::consider(ogi::span<const uint64_t> key,score value,uint64_t candidate,
    bool& duplicate,rs_context_detail::meter& work,uint64_t target) noexcept {
  duplicate=false;if(!wants(value))return true;
  for(uint64_t i=0;i<count;++i){const auto& prior=rows[size_t(i)];bool same=prior.key.size()==key.size();
    for(size_t j=0;same&&j<key.size();++j){if(!work.take())return false;same=prior.key[j]==key[j];}
    if(same){duplicate=true;return (prior.value.total==value.total&&prior.value.ua==value.ua)||
      fail(work.err,errc::invalid_graph,i,"scaffold descriptor has inconsistent objective");}}
  descriptor staged{memory_};if(!copy_key(staged.key,key,memory_,work))return false;
  const bool grows=count<limit;
  if(!work.take(grows?5:4))return false;
  staged.candidate=candidate;staged.target=target;staged.value=value;const auto slot=count<limit?count:uint64_t{0};
  memory_.note_copy(2*sizeof(uint64_t)+sizeof(score));
  if(!install(slot,static_cast<descriptor&&>(staged),work))return false;
  if(grows){++count;memory_.note_copy(sizeof(count));}
  return true;
}
} // namespace ogi_phylo::rs_local_scaffold_detail
