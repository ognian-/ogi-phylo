#include "working_fitch_sparse_internal.hpp"
#include <ogi/utility.hpp>

namespace ogi_phylo::working_fitch_detail {
namespace {
constexpr uint64_t no_site=__UINT64_MAX__;
bool singleton(uint8_t mask) noexcept {return mask&&mask<=15&&!(mask&(mask-1));}
bool valid_cell(const sparse_cell& cell,uint64_t degree,bool leaf,error& err) noexcept {
  if(!cell.mask||cell.mask>15||cell.cost>degree||(leaf&&cell.cost))
    return fail(err,errc::invalid_graph,cell.site,"sparse Fitch cell mask or local cost is invalid");
  for(unsigned base=0;base<4;++base){
    if(cell.counts[base]>degree||(leaf&&cell.counts[base]))
      return fail(err,errc::invalid_graph,cell.site,"sparse Fitch support exceeds its row degree");
  }
  return true;
}
bool default_cell(const sparse_cell& cell,uint64_t degree,uint8_t reference,bool leaf) noexcept {
  if(cell.mask!=reference||cell.cost)return false;
  for(unsigned base=0;base<4;++base)
    if(cell.counts[base]!=(leaf?uint64_t{0}:((reference&(1U<<base))?degree:uint64_t{0})))return false;
  return true;
}
template<class T> bool append_value(buffer<T>& out,const T& value,memory_budget& memory,error& err) noexcept {
  if(out.size()>=__SIZE_MAX__/sizeof(T))return fail(err,errc::overflow,out.size(),"sparse Fitch record extent overflows");
  if(!out.push(value,err))return false;
  memory.note_copy(sizeof(T));return true;
}
uint64_t add_payload(uint64_t total,uint64_t count,uint64_t width) noexcept {
  uint64_t bytes{};
  return checked_mul(count,width,bytes)&&checked_add(total,bytes,total)?total:__UINT64_MAX__;
}
}

void* sparse_support::acquire(void* context,size_t bytes) noexcept {
  auto& self=*static_cast<sparse_support*>(context);
  return self.memory_.allocate(bytes,self.allocation_error_);
}
void sparse_support::release(void* context,void* data) noexcept {
  static_cast<sparse_support*>(context)->memory_.deallocate(data);
}
void sparse_support::reset() noexcept {
  ready_=attempted_=false;rows_.reset();
  references_=buffer<uint8_t>{memory_};last_append_=buffer<uint64_t>{memory_};allocation_error_={};
}
bool sparse_support::initialize(size_t capacity,ogi::span<const uint64_t> degrees,
    ogi::span<const uint8_t> references,error& err) noexcept {
  if(attempted_)return fail(err,errc::invalid_graph,0,"sparse Fitch support initialized twice");
  attempted_=true;
  if(degrees.size()>capacity||(degrees.size()&&!degrees.data)||(references.size()&&!references.data))
    return fail(err,errc::invalid_graph,capacity,"sparse Fitch support input spans exceed row capacity");
  for(const auto mask:references)
    if(!singleton(mask))return fail(err,errc::invalid_graph,0,"sparse Fitch reference is not a singleton");
  const auto bytes=ogi::owned_object_array<sparse_row>::allocation_bytes(capacity);
  uint64_t append_bytes{};
  if(!bytes||!checked_mul(capacity,sizeof(uint64_t),append_bytes)||append_bytes>__SIZE_MAX__)
    return fail(err,errc::overflow,capacity,"sparse Fitch row storage extent overflows");
  allocation_error_={};
  const auto allocated=rows_.try_allocate(capacity,{this,acquire,release});
  if(!allocated){
    if(allocation_error_.code!=errc::none){err=allocation_error_;return false;}
    return fail(err,allocated.error()==ogi::resource_errc::arithmetic_overflow?errc::overflow:errc::resource_limit,
      capacity,"sparse Fitch row allocation failed");
  }
  if(!references_.reserve(references.size(),err)||!last_append_.resize(capacity,err))return false;
  for(const auto mask:references)if(!append_value(references_,mask,memory_,err))return false;
  for(size_t row=0;row<capacity;++row){
    const auto constructed=rows_.try_emplace_back(memory_);
    if(!constructed)return fail(err,errc::invalid_graph,row,"sparse Fitch row prefix exceeds allocated storage");
    rows_[row].degree=row<degrees.size()?degrees[row]:uint64_t{0};
    last_append_[row]=no_site;memory_.note_copy(2*sizeof(uint64_t));
  }
  ready_=true;return true;
}
const sparse_row* sparse_support::row_at(size_t row) const noexcept {
  return ready_&&row<rows_.size()?&rows_[row]:nullptr;
}
sparse_row* sparse_support::row_at(size_t row) noexcept {
  return ready_&&row<rows_.size()?&rows_[row]:nullptr;
}
uint8_t sparse_support::reference(size_t site) const noexcept {
  return ready_&&site<references_.size()?references_[site]:uint8_t{0};
}
sparse_cell sparse_support::value(size_t row,uint64_t site) const noexcept {
  sparse_cell result{};result.site=site;
  const auto* current=row_at(row);if(!current||site>=references_.size())return result;
  size_t begin{},end=current->cells.size();
  while(begin<end){const auto middle=begin+(end-begin)/2;
    if(current->cells[middle].site<site)begin=middle+1;else end=middle;
  }
  if(begin<current->cells.size()&&current->cells[begin].site==site)return current->cells[begin];
  result.mask=references_[size_t(site)];
  if(!current->leaf)for(unsigned base=0;base<4;++base)
    if(result.mask&(1U<<base))result.counts[base]=current->degree;
  return result;
}
bool sparse_support::detach_leaf_cells(size_t row,buffer<sparse_cell>& out,uint64_t& append_site,error& err) noexcept {
  auto* value=row_at(row);
  if(!value||!value->leaf||value->degree||out.capacity()||!out.empty())
    return fail(err,errc::invalid_graph,row,"sparse leaf detach needs a ready leaf and empty same-provider buffer");
  append_site=last_append_[row];out=ogi::move(value->cells);value->cells=buffer<sparse_cell>{memory_};
  last_append_[row]=no_site;memory_.note_copy(2*sizeof(buffer<sparse_cell>)+2*sizeof(uint64_t));return true;
}
bool sparse_support::attach_leaf_cells(size_t row,buffer<sparse_cell>& in,uint64_t append_site,error& err) noexcept {
  auto* value=row_at(row);
  if(!value||!value->leaf||value->degree||value->cells.capacity()||!value->cells.empty()||
      (append_site!=no_site&&append_site>=references_.size())||
      (!in.empty()&&(append_site==no_site||in[in.size()-1].site>append_site)))
    return fail(err,errc::invalid_graph,row,"sparse leaf attach needs a fresh leaf and exact captured coordinate basis");
  value->cells=ogi::move(in);in=buffer<sparse_cell>{memory_};
  last_append_[row]=append_site;
  memory_.note_copy(2*sizeof(buffer<sparse_cell>)+sizeof(uint64_t));return true;
}
bool sparse_support::detach_reference_masks(buffer<uint8_t>& out,error& err) noexcept {
  if(!ready_||out.capacity()||!out.empty())
    return fail(err,errc::invalid_graph,0,"sparse reference detach needs a ready owner and empty same-provider buffer");
  out=ogi::move(references_);references_=buffer<uint8_t>{memory_};ready_=false;
  memory_.note_copy(2*sizeof(buffer<uint8_t>));return true;
}
bool sparse_support::append(const sparse_entry& entry,error& err) noexcept {
  auto* current=entry.row<rows_.size()?row_at(size_t(entry.row)):nullptr;
  const auto& cell=entry.cell;
  if(!current||cell.site>=references_.size())return fail(err,errc::invalid_graph,entry.row,"sparse Fitch append index is invalid");
  const auto previous=last_append_[size_t(entry.row)];
  if((previous!=no_site&&cell.site<=previous)||
     (!current->cells.empty()&&cell.site<=current->cells[current->cells.size()-1].site))
    return fail(err,errc::invalid_graph,cell.site,"sparse Fitch appended sites are not strictly increasing");
  if(!valid_cell(cell,current->degree,current->leaf,err))return false;
  if(!default_cell(cell,current->degree,references_[size_t(cell.site)],current->leaf)&&
     !append_value(current->cells,cell,memory_,err))return false;
  last_append_[size_t(entry.row)]=cell.site;memory_.note_copy(sizeof(uint64_t));return true;
}
bool sparse_support::replacement(size_t row,uint64_t degree,ogi::span<const sparse_cell> patches,
    buffer<sparse_cell>& staged,error& err) const noexcept {
  const auto* current=row_at(row);
  if(!current||(patches.size()&&!patches.data)||&staged==&current->cells)
    return fail(err,errc::invalid_graph,row,"sparse Fitch replacement needs private staged storage");
  for(size_t at=0;at<patches.size();++at){
    if(patches[at].site>=references_.size()||(at&&patches[at-1].site>=patches[at].site))
      return fail(err,errc::invalid_graph,at,"sparse Fitch replacement patches are not sorted unique sites");
    if(!valid_cell(patches[at],degree,current->leaf,err))return false;
  }
  // Plan the exact surviving record count before allocating the replacement.
  // Mostly-overwrite/removal promotions do not reserve old+patch capacity.
  size_t old{},patch{},count{};
  const auto next=[&]() noexcept ->const sparse_cell* {
    if(patch<patches.size()&&(old==current->cells.size()||patches[patch].site<=current->cells[old].site)){
      const auto* selected=&patches[patch++];
      if(old<current->cells.size()&&current->cells[old].site==selected->site)++old;
      return selected;
    }
    return &current->cells[old++];
  };
  while(old<current->cells.size()||patch<patches.size()){
    const auto* selected=next();
    if(selected->site>=references_.size())return fail(err,errc::invalid_graph,selected->site,"sparse Fitch retained site is invalid");
    if(!valid_cell(*selected,degree,current->leaf,err))return false;
    if(!default_cell(*selected,degree,references_[size_t(selected->site)],current->leaf)){
      if(count>=__SIZE_MAX__/sizeof(sparse_cell))return fail(err,errc::overflow,row,"sparse Fitch replacement merge extent overflows");
      ++count;
    }
  }
  staged.clear();if(!staged.reserve(count,err))return false;
  old=patch=0;
  while(old<current->cells.size()||patch<patches.size()){
    const auto* selected=next();
    if(!default_cell(*selected,degree,references_[size_t(selected->site)],current->leaf)&&
       !append_value(staged,*selected,memory_,err))return false;
  }
  return true;
}
uint64_t sparse_support::payload_bytes() const noexcept {
  const auto slots=ogi::owned_object_array<sparse_row>::allocation_bytes(rows_.capacity());
  uint64_t bytes=slots?uint64_t(*slots):__UINT64_MAX__;
  bytes=add_payload(bytes,references_.capacity(),sizeof(uint8_t));
  bytes=add_payload(bytes,last_append_.capacity(),sizeof(uint64_t));
  for(size_t row=0;row<rows_.size();++row)bytes=add_payload(bytes,rows_[row].cells.capacity(),sizeof(sparse_cell));
  return bytes;
}

bool sparse_reduce(const uint64_t counts[4],uint64_t degree,uint8_t fixed,uint8_t& mask,uint64_t& cost,error& err) noexcept {
  if(!counts||(fixed&&!singleton(fixed)))return fail(err,errc::invalid_graph,0,"sparse Fitch fixed state is not a singleton");
  uint64_t maximum{};
  for(unsigned base=0;base<4;++base){
    if(counts[base]>degree)return fail(err,errc::invalid_graph,base,"sparse Fitch support exceeds degree");
    if(counts[base]>maximum)maximum=counts[base];
  }
  uint8_t result{};uint64_t local{};
  if(fixed){
    result=fixed;
    for(unsigned base=0;base<4;++base)if(fixed&(1U<<base))local=degree-counts[base];
  }else{
    for(unsigned base=0;base<4;++base)if(counts[base]==maximum)result|=uint8_t(1U<<base);
    local=degree-maximum;
  }
  mask=result;cost=local;return true;
}
bool sparse_replace(uint64_t counts[4],uint8_t old_mask,uint8_t new_mask,error& err) noexcept {
  if(!counts||old_mask>15||new_mask>15)return fail(err,errc::invalid_graph,0,"sparse Fitch child mask is invalid");
  uint64_t staged[4]{};
  for(unsigned base=0;base<4;++base){
    staged[base]=counts[base];
    if(old_mask&(1U<<base)){
      if(!staged[base])return fail(err,errc::invalid_graph,base,"sparse Fitch child support underflows");
      --staged[base];
    }
    if((new_mask&(1U<<base))&&!checked_add(staged[base],1,staged[base]))
      return fail(err,errc::overflow,base,"sparse Fitch child support overflows");
  }
  for(unsigned base=0;base<4;++base)counts[base]=staged[base];
  return true;
}
bool capture_sparse(buffer<sparse_entry>& out,uint64_t row,uint64_t site,const uint64_t counts[4],
    uint64_t degree,uint8_t mask,uint64_t cost,uint8_t reference,bool leaf,memory_budget& memory,error& err) noexcept {
  if(!counts||!singleton(reference))return fail(err,errc::invalid_graph,site,"sparse Fitch capture reference is invalid");
  sparse_entry entry{};entry.row=row;entry.cell.site=site;entry.cell.mask=mask;entry.cell.cost=cost;
  for(unsigned base=0;base<4;++base)entry.cell.counts[base]=counts[base];
  if(!valid_cell(entry.cell,degree,leaf,err))return false;
  if(default_cell(entry.cell,degree,reference,leaf))return true;
  return append_value(out,entry,memory,err);
}
}
