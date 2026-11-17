#include "working_fitch_internal.hpp"
#include <time.h>

namespace ogi_phylo::working_fitch_detail {
namespace {
uint64_t now() noexcept {timespec t{};return !::clock_gettime(CLOCK_MONOTONIC,&t)?
  uint64_t(t.tv_sec)*1000000000ULL+uint64_t(t.tv_nsec):0;}
uint64_t payload(uint64_t total,uint64_t count,uint64_t width) noexcept {
  uint64_t bytes{};return checked_mul(count,width,bytes)&&checked_add(total,bytes,total)?total:__UINT64_MAX__;
}
bool add(uint64_t& total,uint64_t count,error& err) noexcept {
  return checked_add(total,count,total)||fail(err,errc::overflow,count,"numeric source accounting overflows");
}
bool replace(uint64_t& total,uint64_t old,uint64_t next,error& err) noexcept {
  if(old>total)return fail(err,errc::invalid_graph,old,"numeric source scalar exceeds TOTAL");
  return checked_add(total-old,next,total)||fail(err,errc::overflow,next,"numeric source TOTAL overflows");
}
}
uint64_t scan_index::source_cohort::numeric_payload_bytes() const noexcept {
  auto bytes=payload(payload(payload(0,numeric_map.capacity(),sizeof(numeric_slot)),
    numeric_rows.capacity(),sizeof(numeric_row)),numeric_cells.capacity(),sizeof(sparse_cell));
  bytes=payload(bytes,numeric_previous.capacity(),sizeof(numeric_delta));
  bytes=payload(bytes,numeric_next.capacity(),sizeof(numeric_delta));
  bytes=payload(bytes,numeric_site_map.capacity(),sizeof(numeric_site_slot));
  bytes=payload(bytes,numeric_savings.capacity(),sizeof(uint64_t));
  bytes=payload(bytes,region_support.capacity(),sizeof(region_support_slot));
  bytes=payload(bytes,region_path.capacity(),sizeof(uint64_t));
  bytes=payload(bytes,site_responses.capacity(),sizeof(site_response_slot));
  bytes=payload(bytes,wide_source_sites.capacity(),sizeof(uint64_t));
  return payload(bytes,radius2_siblings.capacity(),sizeof(uint64_t));
}
const scan_index::numeric_row* scan_index::numeric_row_at(const source_cohort& data,uint64_t row) const noexcept {
  if(row>=data.numeric_map.size())return nullptr;
  const auto slot=data.numeric_map[size_t(row)];
  if(slot.generation!=data.numeric_generation||slot.ordinal>=data.numeric_rows.size())return nullptr;
  const auto& result=data.numeric_rows[size_t(slot.ordinal)];return result.row==row?&result:nullptr;
}
bool scan_index::numeric_value(const source_cohort& data,uint64_t row,uint64_t site,sparse_cell& result,error& err) const noexcept {
  if(row>=order_.size()||site>=sites_.size()||row==data.numeric_absent)
    return fail(err,errc::invalid_graph,row,"numeric forest row or coordinate is absent");
  if(const auto* patch=numeric_row_at(data,row)){
    if(patch->begin>data.numeric_cells.size()||patch->count>data.numeric_cells.size()-patch->begin)
      return fail(err,errc::invalid_graph,row,"numeric forest row range exceeds its owner");
    size_t begin=size_t(patch->begin),end=begin+size_t(patch->count);
    while(begin<end){const auto middle=begin+(end-begin)/2;
      if(data.numeric_cells[middle].site<site)begin=middle+1;else end=middle;}
    if(begin<patch->begin+patch->count&&data.numeric_cells[begin].site==site){result=data.numeric_cells[begin];return true;}
    const auto* original=sparse_.row_at(size_t(row));
    if(!original)return fail(err,errc::invalid_graph,row,"numeric forest baseline row is absent");
    if(original->degree!=patch->degree){
      if(data.direct_cut&&!data.suppressed&&data.parent<dense_.size()&&
          dense_[size_t(data.parent)]&&dense_[size_t(data.parent)]-1==row){
        // Only DIRECT's exact non-suppressed P may omit unchanged mask/cost
        // cells. Their COUNTS still changed: reconstruct the actual removal,
        // never old counts or a reference default inferred from absence.
        if(!ready_||!data.ready||!data.numeric_ready||data.index!=this||data.tree!=tree_||
            data.source!=source_||data.epoch!=epoch_||data.src>=dense_.size()||
            !dense_[size_t(data.src)]||original->leaf||original->degree<3||
            patch->degree!=original->degree-1||order_[size_t(row)]!=data.parent)
          return fail(err,errc::invalid_graph,row,"lazy numeric parent has no exact current removal basis");
        const auto source_row=dense_[size_t(data.src)]-1;
        if(source_row>=order_.size()||source_row>=parents_.size()||
            order_[size_t(source_row)]!=data.src||parents_[size_t(source_row)]!=data.parent)
          return fail(err,errc::invalid_graph,data.src,"lazy numeric source parent differs from its baseline");
        auto current=sparse_.value(size_t(row),site);
        const auto old_mask=current.mask;const auto old_cost=current.cost;
        const auto removed=sparse_.value(size_t(source_row),site);
        if(!sparse_replace(current.counts,removed.mask,0,err)||
            !sparse_reduce(current.counts,patch->degree,row==0?old_mask:uint8_t{},current.mask,current.cost,err))return false;
        if(current.mask!=old_mask||current.cost!=old_cost)
          return fail(err,errc::invalid_graph,site,"lazy numeric parent omitted a changed mask or scalar");
        result=current;return true;
      }
      // Every OTHER changed-degree row still patches all old deviations.
      // Absence means the NEW default, never fallthrough to old counts.
      result={};result.site=site;result.mask=sparse_.reference(size_t(site));
      for(unsigned base=0;base<4;++base)if(result.mask&(1U<<base))result.counts[base]=patch->degree;
      return true;
    }
  }
  result=sparse_.value(size_t(row),site);return true;
}
bool scan_index::prepare_numeric_source(const fitch_options& options,memory_budget& memory,source_cohort& out,
    numeric_allowance& allowance,working_fitch_index_metrics& observed,error& err,ogi::stop_token stop) const noexcept {
  if(!options.numeric_source_removal){out.numeric_ready=out.numeric_priority_ready=false;return true;}
  const auto finite=[](uint64_t value) noexcept {return value&&value!=__UINT64_MAX__;};
  if(!options.source_removal_reuse||options.trial_scoring!=fitch_trial_scoring::sparse||
     !finite(options.numeric_source_records)||!finite(options.numeric_source_bytes)||!finite(options.numeric_source_work))
    return fail(err,errc::invalid_graph,0,"numeric source reuse needs sparse cohorts and positive finite limits");
  if(!out.ready||out.index!=this||out.epoch!=epoch_||!sparse_.initialized())
    return fail(err,errc::invalid_graph,0,"numeric source reuse needs its exact structural cohort");
  if(!allowance.bound){allowance.bound=true;allowance.records=options.numeric_source_records;
    allowance.bytes=options.numeric_source_bytes;allowance.work=options.numeric_source_work;}
  else{if(options.numeric_source_records<allowance.records)allowance.records=options.numeric_source_records;
    if(options.numeric_source_bytes<allowance.bytes)allowance.bytes=options.numeric_source_bytes;
    if(options.numeric_source_work<allowance.work)allowance.work=options.numeric_source_work;}
  const auto started=now(),copies=memory.tracked_copy_bytes(),allocations=memory.allocation_count();
  auto& previous=out.numeric_previous;auto& next=out.numeric_next;
  previous.clear();next.clear();
  struct account {
    source_cohort& data;working_fitch_index_metrics& m;memory_budget& memory;
    uint64_t started,copies,allocations;
    ~account(){const auto bytes=data.numeric_payload_bytes();if(bytes>m.numeric_source_payload_bytes)m.numeric_source_payload_bytes=bytes;
      const auto transferred=memory.tracked_copy_bytes()-copies,allocated=memory.allocation_count()-allocations;
      m.numeric_source_copy_bytes=transferred>__UINT64_MAX__-m.numeric_source_copy_bytes?__UINT64_MAX__:m.numeric_source_copy_bytes+transferred;
      m.scratch_allocations=allocated>__UINT64_MAX__-m.scratch_allocations?__UINT64_MAX__:m.scratch_allocations+allocated;
      const auto ended=now();if(ended>=started)m.numeric_source_prepare_ns=ended-started>__UINT64_MAX__-m.numeric_source_prepare_ns?
        __UINT64_MAX__:m.numeric_source_prepare_ns+ended-started;}
  } accounting{out,observed,memory,started,copies,allocations};
  const auto take=[&](uint64_t count=1) noexcept {
    if(stop.stop_requested()){observed.query_cancelled=true;return fail(err,errc::unsupported,allowance.spent,"numeric source preparation cancelled");}
    if(allowance.spent>allowance.work||count>allowance.work-allowance.spent)
      return fail(err,errc::resource_limit,allowance.spent,"numeric source cumulative construction work exhausted");
    allowance.spent+=count;return add(observed.numeric_source_work,count,err);
  };
  const auto live=[&]() noexcept {return out.numeric_payload_bytes();};
  const auto admit=[&](uint64_t extra,bool observe=true) noexcept {
    const auto bytes=live();uint64_t overlap{};
    if(!checked_add(bytes,extra,overlap)||overlap>allowance.bytes)
      return fail(err,errc::resource_limit,bytes,"numeric source payload/growth overlap exceeds limit");
    if(observe&&overlap>observed.numeric_source_workspace_bytes)observed.numeric_source_workspace_bytes=overlap;
    return true;
  };
  const auto reserve=[&](auto& values,size_t count) noexcept {
    if(count<=values.capacity())return true;
    uint64_t extra{};if(!checked_mul(count,sizeof(values[0]),extra))return fail(err,errc::overflow,count,"numeric source storage extent overflows");
    if(!take()||!admit(extra,false))return false;
    const auto overlap=live()+extra; // checked by admission, before old allocation retires
    if(!values.reserve(count,err))return false;
    if(overlap>observed.numeric_source_workspace_bytes)observed.numeric_source_workspace_bytes=overlap;
    return true;
  };
  const auto append=[&](auto& values,const auto& value,size_t bound) noexcept {
    if(values.size()>=bound)return fail(err,errc::resource_limit,values.size(),"numeric source record limit exhausted");
    if(values.size()==values.capacity()){
      const auto old=values.capacity(),capacity=old?(old>bound-old?bound:old*2):(bound<16?bound:size_t{16});
      if(!reserve(values,capacity))return false;
    }
    if(!take()||!values.push(value,err))return false;
    memory.note_copy(sizeof(value));return true;
  };
  if(!admit(0))return false;
  if(out.numeric_cells.size()>allowance.records||allowance.spent>allowance.work)
    return fail(err,errc::resource_limit,allowance.spent,"numeric source narrowed allowance is exhausted");
  if(out.numeric_ready)return take()&&add(observed.numeric_source_hits,1,err);
  out.numeric_ready=out.numeric_priority_ready=false;
  out.numeric_rows.clear();out.numeric_cells.clear();out.numeric_savings.clear();
  if(!take()||!add(observed.numeric_source_builds,1,err))return false;
  if(allowance.generation==__UINT64_MAX__)return fail(err,errc::overflow,0,"numeric source generation exhausted");
  out.numeric_generation=++allowance.generation;
  // The index admitted this fixed row-growth plan at preparation. Reserve it
  // once per lane; initialize only rows that have actually become live.
  const auto planned_rows=costs_.capacity();
  if(planned_rows<order_.size())return fail(err,errc::invalid_graph,0,"numeric source row plan is smaller than its baseline");
  const auto before=out.numeric_map.size();
  if(before<order_.size()&&(!reserve(out.numeric_map,planned_rows)||!take(order_.size()-before)||
     !out.numeric_map.resize(order_.size(),err)||!add(observed.numeric_source_map_initializations,order_.size()-before,err)))return false;
  if(out.direct_cut){
    const auto site_before=out.numeric_site_map.size();
    if(site_before<sites_.size()&&(!reserve(out.numeric_site_map,sites_.size())||!take(sites_.size()-site_before)||
       !out.numeric_site_map.resize(sites_.size(),err)||
       !add(observed.numeric_source_map_initializations,sites_.size()-site_before,err)))return false;
  }
  const auto delta=[&](uint64_t site,uint64_t removed,uint64_t added) noexcept {
    if(!out.direct_cut||removed==added)return true;
    if(site>=out.numeric_site_map.size())return fail(err,errc::invalid_graph,site,"numeric source cost coordinate is absent");
    if(!take())return false;
    auto& value=out.numeric_site_map[size_t(site)];
    if(value.generation!=out.numeric_generation){
      if(!append(out.numeric_savings,site,sites_.size()))return false;
      value={out.numeric_generation,removed,added};memory.note_copy(sizeof(numeric_site_slot));return true;
    }
    if(!add(value.removed_cost,removed,err)||!add(value.added_cost,added,err))return false;
    memory.note_copy(2*sizeof(uint64_t));return true;
  };
  uint64_t source_row{},bridge_row{};
  const bool direct=out.direct_cut;
  if(out.src>=dense_.size()||!dense_[size_t(out.src)]||(!direct&&out.ancestors.empty()))
    return fail(err,errc::invalid_graph,out.src,"numeric source removal endpoints are absent");
  source_row=dense_[size_t(out.src)]-1;
  uint64_t parent_row{},direct_row{spr_no_id};
  if(direct){
    if(!tree_||out.tree!=tree_||!tree_->usable()||tree_->trial_pending()||order_.empty()||
       parents_.size()<order_.size()||order_[0]!=tree_->root()||parents_[0]!=spr_no_id||
       tree_->root()>=dense_.size()||dense_[size_t(tree_->root())]!=1)
      return fail(err,errc::invalid_graph,out.src,"numeric direct path has no current fixed-UA basis");
    if(!take(2)||!add(observed.source_ancestor_visits,1,err))return false;
    if(source_row>=order_.size()||source_row>=parents_.size()||out.parent>=dense_.size()||
       !dense_[size_t(out.parent)]||parents_[size_t(source_row)]!=out.parent)
      return fail(err,errc::invalid_graph,out.parent,"numeric direct parent is absent from baseline");
    parent_row=dense_[size_t(out.parent)]-1;
    if(parent_row>=order_.size()||order_[size_t(parent_row)]!=out.parent||!parent_row)
      return fail(err,errc::invalid_graph,out.parent,"numeric direct parent row is invalid");
    direct_row=parent_row;
  }else parent_row=out.ancestors[0];
  const auto direct_parent=[&](uint64_t row,uint64_t& next_row) noexcept {
    if(!take(2)||!add(observed.source_ancestor_visits,1,err))return false;
    if(!row||row>=order_.size()||row>=parents_.size())
      return fail(err,errc::invalid_graph,row,"numeric lazy parent step is outside baseline");
    const auto id=parents_[size_t(row)];
    if(id==spr_no_id||id>=dense_.size()||!dense_[size_t(id)])
      return fail(err,errc::invalid_graph,id,"numeric lazy parent is absent from baseline");
    next_row=dense_[size_t(id)]-1;
    return (next_row<order_.size()&&next_row!=row&&order_[size_t(next_row)]==id)||
      fail(err,errc::invalid_graph,id,"numeric lazy parent row is invalid");
  };
  if(out.suppressed){if(out.bridge>=dense_.size()||!dense_[size_t(out.bridge)]||(!direct&&out.ancestors.size()<2))
      return fail(err,errc::invalid_graph,out.bridge,"numeric suppressed bridge is absent");
    bridge_row=dense_[size_t(out.bridge)]-1;out.numeric_absent=parent_row;
    if(direct&&!direct_parent(parent_row,direct_row))return false;
  }else out.numeric_absent=spr_no_id;
  out.numeric_total=score_;out.numeric_ua=ua_score_;
  if(out.suppressed&&(!take()||!replace(out.numeric_total,costs_[size_t(parent_row)],0,err)))return false;
  // S/P (non-suppression), or retired P/bridge (direct suppression), are
  // already complete seed rows of sorted out.sites. No surviving G scan.
  const auto* removed_seed=sparse_.row_at(size_t(out.suppressed?parent_row:source_row));
  const auto* bridge_seed=out.direct_cut&&out.suppressed?sparse_.row_at(size_t(bridge_row)):nullptr;
  size_t removed_cursor{},owner_cursor{},bridge_cursor{};
  const auto seed_value=[&](const sparse_row* seed,size_t& cursor,uint64_t site,sparse_cell& result) noexcept {
    if(!seed||site>=sites_.size())return fail(err,errc::invalid_graph,site,"numeric seed cursor is outside its row/site basis");
    while(cursor<seed->cells.size()&&seed->cells[cursor].site<site){
      if(!take())return false;
      ++cursor;
    }
    if(cursor<seed->cells.size()&&seed->cells[cursor].site==site){
      if(!take())return false;
      result=seed->cells[cursor++];
    }else{
      result={};result.site=site;result.mask=sparse_.reference(size_t(site));
      // Reconstruct the OLD baseline row default, before source removal.
      if(!seed->leaf)for(unsigned state=0;state<4;++state)
        if(result.mask&(1U<<state))result.counts[state]=seed->degree;
    }
    return add(observed.numeric_source_lookups,1,err);
  };
  const size_t first=out.suppressed?1:0;
  for(size_t at=first;direct?direct_row!=spr_no_id:at<out.ancestors.size();++at){
    if(at>first&&previous.empty())break;
    if(direct&&at-first>=order_.size())
      return fail(err,errc::invalid_graph,direct_row,"numeric lazy ancestor step limit exhausted");
    if(!take())return false;
    const auto row=direct?direct_row:out.ancestors[at];const auto* owner=sparse_.row_at(size_t(row));
    if(!owner||owner->leaf||(!out.suppressed&&at==first&&!owner->degree))
      return fail(err,errc::invalid_graph,row,"numeric removal ancestor has invalid degree");
    const auto degree=owner->degree-uint64_t(!out.suppressed&&at==first);
    const auto ordinal=out.numeric_rows.size(),begin=out.numeric_cells.size();
    if(!append(out.numeric_rows,numeric_row{row,begin,0,degree},order_.size()))return false;
    out.numeric_map[size_t(row)]={out.numeric_generation,ordinal};memory.note_copy(sizeof(numeric_slot));
    if(!add(observed.numeric_source_rows,1,err))return false;
    next.clear();const auto count=at==first?out.sites.size():previous.size();
    for(size_t pos=0;pos<count;++pos){
      if(!take(3))return false;
      const auto site=at==first?out.sites[pos]:previous[pos].site;
      sparse_cell cell{};
      uint8_t old_mask{},new_mask{};
      if(at==first&&out.direct_cut&&out.suppressed){
        sparse_cell removed{},bridge{};
        if(!seed_value(removed_seed,removed_cursor,site,removed))return false;
        old_mask=removed.mask;
        // Retire P's scalar even when equal P/bridge messages skip G.
        if(!delta(site,removed.cost,0)||!seed_value(bridge_seed,bridge_cursor,site,bridge))return false;
        new_mask=bridge.mask;
        if(old_mask==new_mask)continue;
        cell=sparse_.value(size_t(row),site);
        if(!add(observed.numeric_source_lookups,1,err))return false;
      }else{
        if(at==first&&!out.suppressed){
          if(!seed_value(owner,owner_cursor,site,cell))return false;
        }else{
          cell=sparse_.value(size_t(row),site);
          if(!add(observed.numeric_source_lookups,1,err))return false;
        }
        if(at==first){
          sparse_cell removed{};
          if(!out.suppressed){if(!seed_value(removed_seed,removed_cursor,site,removed))return false;}
          else{
            removed=sparse_.value(size_t(parent_row),site);
            if(!add(observed.numeric_source_lookups,1,err))return false;
          }
          old_mask=removed.mask;
          if(out.suppressed){
            if(!delta(site,removed.cost,0))return false;
            new_mask=sparse_.value(size_t(bridge_row),site).mask;
            if(!add(observed.numeric_source_lookups,1,err))return false;
          }
        }else{old_mask=previous[pos].old_mask;new_mask=previous[pos].new_mask;}
      }
      const auto old=cell;
      if(!sparse_replace(cell.counts,old_mask,new_mask,err)||
         !sparse_reduce(cell.counts,degree,row==0?old.mask:uint8_t{},cell.mask,cell.cost,err)||
         !replace(out.numeric_total,old.cost,cell.cost,err)||
         (row==0&&!replace(out.numeric_ua,old.cost,cell.cost,err))||
         !delta(site,old.cost,cell.cost)||
         !add(observed.numeric_source_node_site_cells,1,err)||
         !add(observed.numeric_source_edge_site_cells,new_mask?2:1,err))return false;
      // Preserve every reduction/scalar/K effect above. Only DIRECT's first
      // non-suppressed P defers unchanged mask/cost COUNTS to numeric_value.
      if(!(direct&&!out.suppressed&&at==first&&row==parent_row&&cell.mask==old.mask&&cell.cost==old.cost)){
        if(!append(out.numeric_cells,cell,size_t(allowance.records<__SIZE_MAX__?allowance.records:__SIZE_MAX__))||
           !add(observed.numeric_source_record_writes,1,err))return false;
      }
      if(out.numeric_cells.size()>observed.numeric_source_peak_records)observed.numeric_source_peak_records=out.numeric_cells.size();
      // A stable normalized mask can still change the scalar above. Only
      // outgoing-mask changes cause the next ancestor's response to change.
      if(cell.mask!=old.mask&&!append(next,numeric_delta{site,old.mask,cell.mask},sites_.size()))return false;
    }
    out.numeric_rows[ordinal].count=out.numeric_cells.size()-begin;memory.note_copy(sizeof(uint64_t));
    auto swap=ogi::move(previous);previous=ogi::move(next);next=ogi::move(swap);
    if(direct){
      // Scalar and actual-UA changes above are complete before propagation stops.
      if(!row||previous.empty())direct_row=spr_no_id;
      else if(!direct_parent(row,direct_row))return false;
    }
  }
  if(out.direct_cut){
    size_t retained{};
    for(const auto site:out.numeric_savings){
      if(!take())return false;
      const auto value=out.numeric_site_map[size_t(site)];
      if(value.generation!=out.numeric_generation||value.removed_cost<value.added_cost||
          value.removed_cost-value.added_cost>1)
        return fail(err,errc::invalid_graph,site,"numeric cut site is not a zero/unit saving");
      if(value.removed_cost>value.added_cost){
        out.numeric_savings[retained++]=site;memory.note_copy(sizeof(uint64_t));
      }
    }
    if(out.numeric_total>score_||score_-out.numeric_total!=retained)
      return fail(err,errc::invalid_graph,0,"numeric cut-saving sites disagree with forest TOTAL");
    if(!out.numeric_savings.resize(retained,err))return false;
  }
  if(!take()||!admit(0)||!add(observed.numeric_source_completed,1,err))return false;
  out.numeric_priority_ready=out.direct_cut;out.numeric_ready=true;return true;
}
} // namespace ogi_phylo::working_fitch_detail
