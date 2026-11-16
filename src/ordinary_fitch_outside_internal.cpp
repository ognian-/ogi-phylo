#include "ordinary_fitch_outside_internal.hpp"
#include <ogi_phylo/working_fitch.hpp>

namespace ogi_phylo::working_fitch_detail {
namespace {
bool increase(uint64_t& value,uint64_t amount,error& err) noexcept {
  return checked_add(value,amount,value)||fail(err,errc::overflow,0,"baseline outside-mask work overflows");
}
uint64_t payload_bound(uint64_t total,uint64_t count,uint64_t width) noexcept {
  uint64_t amount{};
  return checked_mul(count,width,amount)&&checked_add(total,amount,total)?total:__UINT64_MAX__;
}
uint64_t mix(uint64_t value) noexcept {
  value^=value>>30;value*=0xbf58476d1ce4e5b9ULL;
  value^=value>>27;value*=0x94d049bb133111ebULL;
  return value^(value>>31);
}
bool singleton(uint8_t mask) noexcept {return mask&&mask<=15&&!(mask&(mask-1));}
}

uint64_t baseline_outside_cache::payload_bytes() const noexcept {
  return payload_bound(payload_bound(0,slots_.capacity(),sizeof(slot)),path_.capacity(),sizeof(uint64_t));
}
void baseline_outside_cache::invalidate() noexcept {
  if(generation_==__UINT64_MAX__){
    for(auto& value:slots_)value.generation=0;
    generation_=1;
  }else ++generation_;
  path_.clear();basis_=nullptr;parents_=dense_=nullptr;parent_count_=dense_count_=0;
  workspace_=payload_bytes();
}

bool baseline_outside_cache::mask(const sparse_support& support,
    ogi::span<const uint64_t> parents,ogi::span<const uint64_t> dense,
    uint64_t row,uint64_t site,working_fitch_index_metrics& observed,
    uint8_t& output,error& err,ogi::stop_token cancellation) noexcept {
  const auto observe=[&](uint64_t overlap=0) noexcept {
    const auto bytes=payload_bound(payload_bytes(),overlap,1);
    if(bytes>workspace_)workspace_=bytes;
    if(workspace_>observed.query_workspace_bytes)observed.query_workspace_bytes=workspace_;
  };
  observe();
  const auto check_cancel=[&](uint64_t at) noexcept {
    if(!cancellation.stop_requested())return true;
    observed.query_cancelled=true;
    return fail(err,errc::unsupported,at,"baseline outside-mask query cancelled");
  };
  if(!memory_||!support.initialized()||!parents.size()||!parents.data||!dense.size()||!dense.data||
      parents.size()>support.row_capacity()||row>=parents.size()||site>=support.site_count()||parents[0]!=spr_no_id)
    return fail(err,errc::invalid_graph,row,"baseline outside-mask binding or handle is invalid");
  const auto* root=support.row_at(0);const auto* requested=support.row_at(size_t(row));
  if(!root||root->leaf||root->degree!=1||!requested||(requested->leaf&&requested->degree)||
      (row&&!requested->leaf&&!requested->degree)||!singleton(support.reference(size_t(site))))
    return fail(err,errc::invalid_graph,site,"baseline outside-mask row metadata is invalid");
  if(basis_&&(basis_!=&support||parents_!=parents.data||dense_!=dense.data||
      parent_count_!=parents.size()||dense_count_!=dense.size()))
    return fail(err,errc::invalid_graph,row,"baseline outside-mask basis changed without invalidation");
  if(!check_cancel(row))return false;
  if(slots_.empty()){
    const auto before=memory_->allocation_count();const auto old=slots_.capacity();
    if(!slots_.resize(slot_limit,err)){observe();return false;}
    observe(payload_bound(0,old,sizeof(slot)));
    if(!increase(observed.scratch_allocations,memory_->allocation_count()-before,err))return false;
  }
  if(slots_.size()!=slot_limit)return fail(err,errc::invalid_graph,0,"baseline outside-mask slot extent changed");
  basis_=&support;parents_=parents.data;dense_=dense.data;parent_count_=parents.size();dense_count_=dense.size();
  const auto bucket=[&](uint64_t at) noexcept ->slot& {
    return slots_[size_t(mix(at^mix(site+0x9e3779b97f4a7c15ULL))&(slot_limit-1))];
  };
  const auto find=[&](uint64_t at,uint8_t& value) noexcept {
    const auto& saved=bucket(at);
    if(saved.generation!=generation_||saved.row!=at||saved.site!=site)return false;
    value=saved.mask;return true;
  };
  const auto save=[&](uint64_t at,uint8_t value) noexcept {
    const slot staged{generation_,at,site,value};bucket(at)=staged;memory_->note_copy(sizeof(slot));
  };
  const auto read=[&](uint64_t at,sparse_cell& value) noexcept {
    if(at>=parents.size())return fail(err,errc::invalid_graph,at,"baseline outside-mask row exceeds binding");
    const auto* description=support.row_at(size_t(at));
    if(!description||(description->leaf&&description->degree))
      return fail(err,errc::invalid_graph,at,"baseline outside-mask row metadata is invalid");
    if(!increase(observed.sparse_support_lookups,1,err))return false;
    value=support.value(size_t(at),site);
    if(value.site!=site||!value.mask||value.mask>15||value.cost>description->degree||(description->leaf&&value.cost))
      return fail(err,errc::invalid_graph,site,"baseline outside-mask sparse value is invalid");
    bool is_default=value.mask==support.reference(size_t(site))&&!value.cost;
    for(unsigned base=0;base<4;++base){
      if(value.counts[base]>description->degree||(description->leaf&&value.counts[base]))
        return fail(err,errc::invalid_graph,site,"baseline outside-mask support exceeds its degree");
      const auto expected=description->leaf?uint64_t{0}:
        ((support.reference(size_t(site))&(1U<<base))?description->degree:uint64_t{0});
      is_default&=value.counts[base]==expected;
    }
    return !is_default||increase(observed.sparse_default_lookups,1,err);
  };
  const auto parent_of=[&](uint64_t at,uint64_t& parent) noexcept {
    if(!at||at>=parents.size())return fail(err,errc::invalid_graph,at,"baseline outside-mask parent row is invalid");
    if(!increase(observed.ancestor_visits,1,err))return false;
    const auto id=parents[size_t(at)];
    if(id>=dense.size()||!dense[size_t(id)]||dense[size_t(id)]>parents.size())
      return fail(err,errc::invalid_graph,at,"baseline outside-mask parent node is absent from dense rows");
    parent=dense[size_t(id)]-1;const auto* description=support.row_at(size_t(parent));
    if(parent==at||!description||description->leaf||!description->degree)
      return fail(err,errc::invalid_graph,at,"baseline outside-mask parent component is invalid");
    return true;
  };
  const auto push=[&](uint64_t at) noexcept {
    if(path_.size()>=parents.size())return fail(err,errc::invalid_graph,at,"baseline outside-mask path exceeds row count");
    if(path_.size()==path_.capacity()){
      const auto old=path_.capacity();size_t next=old?old:16;
      if(old){if(next>__SIZE_MAX__/2)next=parents.size();else next*=2;}
      if(next>parents.size())next=parents.size();
      if(next<=old)return fail(err,errc::overflow,at,"baseline outside-mask path growth overflows");
      const auto before=memory_->allocation_count();
      if(!path_.reserve(next,err)){observe();return false;}
      observe(payload_bound(0,old,sizeof(uint64_t)));
      if(!increase(observed.scratch_allocations,memory_->allocation_count()-before,err))return false;
    }
    if(!path_.push(at,err))return false;
    memory_->note_copy(sizeof(uint64_t));return true;
  };
  path_.clear();uint64_t current=row;uint8_t result{};
  for(size_t hops=0;;++hops){
    if(hops>=parents.size())return fail(err,errc::invalid_graph,current,"baseline outside-mask parent cycle");
    if(!check_cancel(current))return false;
    if(find(current,result)){
      if(!result||result>15)return fail(err,errc::invalid_graph,current,"baseline outside-mask cached mask is invalid");
      break;
    }
    if(!current){
      sparse_cell anchor{};if(!read(0,anchor))return false;
      if(!singleton(anchor.mask))return fail(err,errc::invalid_graph,site,"baseline outside-mask UA anchor is not fixed");
      result=anchor.mask;save(0,result);break;
    }
    uint64_t parent{};if(!parent_of(current,parent))return false;
    if(!parent){
      sparse_cell anchor{};if(!read(0,anchor))return false;
      if(!singleton(anchor.mask))return fail(err,errc::invalid_graph,site,"baseline outside-mask UA anchor is not fixed");
      result=anchor.mask;save(current,result);break;
    }
    if(!push(current))return false;
    current=parent;
  }
  for(size_t at=path_.size();at-- >0;){
    const auto child=path_[at];if(!check_cancel(child))return false;
    sparse_cell parent{},inside{};if(!read(current,parent)||!read(child,inside))return false;
    const auto* description=support.row_at(size_t(current));
    if(!description||description->leaf||!description->degree)
      return fail(err,errc::invalid_graph,current,"baseline outside-mask reduction needs an internal parent");
    uint64_t counts[4]{};for(unsigned base=0;base<4;++base)counts[base]=parent.counts[base];
    if(!increase(observed.edge_site_cells,2,err)||!increase(observed.sparse_edge_deltas,2,err)||
        !increase(observed.node_site_cells,1,err)||!sparse_replace(counts,inside.mask,result,err))return false;
    uint8_t reduced{};uint64_t cost{};
    if(!sparse_reduce(counts,description->degree,0,reduced,cost,err))return false;
    result=reduced;save(child,result);current=child;
  }
  if(!check_cancel(row))return false;
  observe();output=result;err={};return true;
}
} // namespace ogi_phylo::working_fitch_detail
