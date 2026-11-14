#include "rs_local_scaffold_binding_internal.hpp"
#include <ogi/external_id_index.hpp>

namespace ogi_phylo::rs_local_scaffold_detail {
namespace {
uint64_t hash(uint64_t value) noexcept {
  value=(value^(value>>30))*uint64_t{0xbf58476d1ce4e5b9ULL};
  value=(value^(value>>27))*uint64_t{0x94d049bb133111ebULL};return value^(value>>31);
}
}
bool source_binding::position(uint64_t form,uint64_t& found,size_t& slot,rs_context_detail::meter& work) const noexcept {
  struct request {const source_binding& owner;uint64_t form;rs_context_detail::meter& work;} input{*this,form,work};
  const auto result=ogi::probe_external_ids({slots_.data(),slots_.size()},hash(form),
    {&input,[](void* opaque,uint64_t id) noexcept {
      using action=ogi::external_id_index_action;auto& value=*static_cast<request*>(opaque);
      if(!value.work.take())return action::reject;
      if(id>value.owner.rows_.size()){
        fail(value.work.err,errc::invalid_graph,id,"scaffold source binding row is invalid");return action::reject;}
      return id&&value.owner.rows_[size_t(id-1)].form==value.form?action::match:action::next;
    }});
  if(!result){if(result.error()==ogi::external_id_index_errc::visitor_rejected)return false;
    return fail(work.err,result.error()==ogi::external_id_index_errc::extent_overflow?errc::overflow:errc::invalid_graph,
      form,"scaffold source binding index is invalid");}
  found=result->id;slot=result->slot;return true;
}
bool source_binding::initialize(ogi::span<const rs_context_detail::fixed_node> source,rs_context_detail::meter& work) noexcept {
  if(source.empty()||!source.data||!rows_.empty()||!slots_.empty())
    return fail(work.err,errc::invalid_graph,0,"scaffold source binding needs fresh exact rows");
  if(source.size()>__SIZE_MAX__/2)return fail(work.err,errc::overflow,0,"scaffold source binding extent overflows");
  size_t capacity=1;const auto minimum=source.size()*2;
  while(capacity<minimum){if(!work.take())return false;
    if(capacity>__SIZE_MAX__/2)return fail(work.err,errc::overflow,0,"scaffold source binding capacity overflows");
    capacity*=2;}
  if(capacity>__SIZE_MAX__/sizeof(uint64_t)||source.size()>__SIZE_MAX__/sizeof(row))
    return fail(work.err,errc::overflow,0,"scaffold source binding byte extent overflows");
  if(!work.take()||!slots_.reserve(capacity,work.err))return false;
  if(!work.take(capacity)||!slots_.resize(capacity,work.err))return false;
  memory_.note_copy(capacity*sizeof(uint64_t));
  if(!work.take()||!rows_.reserve(source.size(),work.err))return false;
  for(size_t i=0;i<source.size();++i){uint64_t found{};size_t slot{};
    if(!position(source[i].source,found,slot,work))return false;
    if(found)return fail(work.err,errc::invalid_graph,source[i].source,"scaffold prepared source identity is repeated");
    if(!work.take(2)||!rows_.push({source[i].source,uint64_t(i)},work.err))return false;
    slots_[slot]=uint64_t(i)+1;memory_.note_copy(sizeof(row)+sizeof(uint64_t));}
  return true;
}
bool source_binding::lookup(uint64_t form,uint64_t& prepared,rs_context_detail::meter& work) const noexcept {
  uint64_t found{};size_t slot{};if(!position(form,found,slot,work))return false;
  prepared=found?rows_[size_t(found-1)].prepared:__UINT64_MAX__;return true;
}
}
