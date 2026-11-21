#include <ogi_phylo/native_context_response.hpp>
#include "native_context_search_internal.hpp"

namespace ogi_phylo {
namespace {
bool finite_response(uint64_t n) noexcept {return n&&n!=native_context_none;}
}
bool native_context_response_reservation(const native_context_response_capture& capture,uint64_t& bytes,error& e) noexcept {
  uint64_t reserved{};
  if(capture.sink){const auto& l=capture.limits;
    if(!finite_response(l.owner_bytes)||!finite_response(l.scratch_bytes)||!finite_response(l.max_work)||
       !finite_response(l.max_masks)||!finite_response(l.max_classes))
      return fail(e,errc::resource_limit,0,"endpoint response capture needs finite limits");
    if(!checked_add(l.owner_bytes,l.scratch_bytes,reserved))
      return fail(e,errc::overflow,0,"endpoint response reservation overflows");
  }
  bytes=reserved;e={};return true;
}
void native_context_owned_response::reset() noexcept {
  cells_=buffer<native_context_response_cell>{memory_};site_classes_=buffer<uint64_t>{memory_};columns_=inside_=endpoint_index_=0;ready_=false;
}
bool native_context_owned_response::copy(const native_context_response_view& view,uint64_t max_work,uint64_t max_masks,
    native_context_response_copy_report& report,error& e) noexcept {
  report={};e={};report.limit_bytes=memory_.limit();
  if(ready_||!cells_.empty()||!site_classes_.empty()||!finite_response(memory_.limit())||!finite_response(max_work)||!finite_response(max_masks)||
     !view.scope||!view.original_witness||!view.endpoint||(view.class_count&&!view.cells)||
     (view.site_count&&!view.site_classes)||view.site_count!=view.original_columns)
    return fail(e,errc::invalid_graph,0,"endpoint response copy needs a fresh bounded owner and complete lease");
  report.attempted=true;
  uint64_t work{};
  if(view.class_count>max_masks||!checked_mul(view.class_count,2,work)||!checked_add(work,view.site_count,work)||work>max_work)
    return fail(e,errc::resource_limit,view.class_count,"endpoint response copy mask/work cap exceeded");
  bool okay{};
  {
    buffer<native_context_response_cell> staged{memory_};buffer<uint64_t> sites{memory_},counts{memory_};uint64_t weight{},bytes{},site_bytes{};
    okay=[&]() noexcept {
      if(!checked_mul(view.class_count,sizeof(native_context_response_cell),bytes)||!checked_mul(view.site_count,sizeof(uint64_t),site_bytes)||
         !checked_add(bytes,site_bytes,bytes))return fail(e,errc::overflow,0,"endpoint response copy extent overflows");
      if(!staged.resize(view.class_count,e)||!sites.resize(view.site_count,e)||!counts.resize(view.class_count,e))return false;
      for(size_t i=0;i<view.class_count;++i){const auto& c=view.cells[i];++report.work;
        if(c.original_class!=i||!c.weight||!c.representative_site||c.representative_site>view.original_columns||
           c.reference>3||!c.mask||c.mask>15||!checked_add(weight,c.weight,weight))
          return fail(e,errc::invalid_graph,i,"endpoint response copy has invalid original-class cells");
        staged[i]=c;
      }
      if(weight!=view.original_columns)return fail(e,errc::invalid_graph,weight,"endpoint response copy does not cover original columns");
      for(size_t i=0;i<view.site_count;++i){const auto cl=view.site_classes[i];++report.work;
        if(cl>=view.class_count||(!counts[size_t(cl)]&&staged[size_t(cl)].representative_site!=i+1)||
           !checked_add(counts[size_t(cl)],1,counts[size_t(cl)]))return fail(e,errc::invalid_graph,i,"endpoint response copy has an invalid column class");
        sites[i]=cl;
      }
      for(size_t i=0;i<view.class_count;++i){const auto& c=staged[i];++report.work;
        if(counts[i]!=c.weight||sites[size_t(c.representative_site-1)]!=i)return fail(e,errc::invalid_graph,i,"endpoint response copied class membership differs");
      }
      memory_.note_copy(bytes);report.copy_bytes=bytes;
      cells_=static_cast<buffer<native_context_response_cell>&&>(staged);
      site_classes_=static_cast<buffer<uint64_t>&&>(sites);
      columns_=view.original_columns;inside_=view.weighted_inside;endpoint_index_=view.endpoint_index;ready_=true;
      report.classes=view.class_count;report.original_columns=view.original_columns;report.masks=view.class_count;report.completed=true;return true;
    }();
  }
  report.current_bytes=memory_.current();report.peak_bytes=memory_.peak();return okay;
}
} // namespace ogi_phylo

namespace ogi_phylo::native_context_detail {
bool capture_context_responses(const state& prepared,const native_context_boundary* scope,const native_context_local_batch& batch,
    native_context_response_capture capture,native_context_response_report& report,error& e,ogi::stop_token stop) noexcept {
  report={};e={};report.owners_retired=true;if(!capture.sink)return true;
  report.enabled=true;report.requested=batch.count;const auto began=clock_ns();
  const auto finish_early=[&]() noexcept {report.refused=true;report.problem=e;report.cancelled=stop.stop_requested();report.total_ns=clock_ns()-began;return false;};
  if(!native_context_response_reservation(capture,report.reserved_bytes,e)){
    // Invalid optional resource controls do not poison an otherwise valid endpoint.
    e.code=errc::resource_limit;return finish_early();
  }
  const auto& observed=prepared.observed();report.classes=observed.class_count();report.original_columns=observed.site_count();
  if(!scope||!prepared.report.prepared||!batch.rows||!batch.count||batch.count>native_context_max_outcomes||prepared.leaves().empty()){
    report.invalid=true;fail(e,errc::invalid_graph,0,"endpoint response capture needs a complete same-boundary batch");return finish_early();
  }
  uint64_t total_masks{};
  if(report.classes>capture.limits.max_classes||report.original_columns>capture.limits.max_work||
     !checked_mul(report.classes,batch.count,total_masks)||total_masks>capture.limits.max_masks){
    fail(e,errc::resource_limit,report.classes,"endpoint response class/mask allowance exhausted");return finish_early();
  }
  memory_budget owner{capture.limits.owner_bytes},scratch{capture.limits.scratch_bytes};native_context_report evaluation{};
  const bool okay=[&]() noexcept {
    uint64_t extent=prepared.slots;
    for(size_t i=0;i<batch.count;++i){const auto& row=batch.rows[i];
      if(row.scope!=scope||!row.nodes||!row.node_count||row.root>=row.node_count||row.nodes[row.root].parent!=none)
        return fail(e,errc::invalid_graph,i,"endpoint response lease has a different or incomplete frame");
      if(row.node_count>extent)extent=row.node_count;
    }
    auto limits=prepared.limits;limits.max_work=capture.limits.max_work;limits.max_scan_ns=0;limits.starts=1;
    limits.observer=nullptr;limits.observer_context=nullptr;limits.outcome_sink=nullptr;limits.outcome_context=nullptr;
    limits.outcomes.max_count=0;limits.outcomes.max_bytes=0;limits.outcomes.response_diversity=false;
    state evaluated{prepared.witness,prepared.target,owner,scratch,limits,evaluation,e,stop};evaluated.prepared_source=&prepared;
    if(!evaluated.prepare_search(extent))return false;
    // Reuse Native's actual compressed grouping; do not reconstruct it by hashes
    // or relabel bit positions as original/ordinary chart pattern ordinals.
    buffer<uint64_t> raw_pattern{owner,true},class_pattern{owner,true},sites{owner,true},counts{scratch,true};
    buffer<native_context_response_cell> cells{owner,true};buffer<uint8_t> seen{scratch,true};
    uint64_t initialization{};
    if(!checked_add(evaluated.raw_classes.size(),report.classes,initialization))return fail(e,errc::overflow,0,"endpoint response frame extent overflows");
    if(report.classes>__SIZE_MAX__||report.original_columns>__SIZE_MAX__)return fail(e,errc::resource_limit,0,"endpoint response frame exceeds host extent");
    if(!evaluated.take(initialization)||
       !raw_pattern.resize(evaluated.raw_classes.size(),e)||!class_pattern.resize(size_t(report.classes),e)||
       !cells.resize(size_t(report.classes),e)||!sites.resize(size_t(report.original_columns),e)||
       !counts.resize(size_t(report.classes),e)||!seen.resize(evaluated.leaves().size(),e))return false;
    for(auto& value:raw_pattern)value=none;for(auto& value:class_pattern)value=none;
    for(size_t p=0;p<evaluated.patterns.size();++p){const auto row=evaluated.patterns[p].row;
      if(!evaluated.take()||row>=raw_pattern.size())return e.code!=errc::none?false:fail(e,errc::invalid_graph,row,"endpoint response representative row is absent");
      raw_pattern[size_t(row)]=p;
    }
    uint64_t current=none;
    for(const auto row:evaluated.active_rows){
      if(!evaluated.take()||row>=raw_pattern.size())return e.code!=errc::none?false:fail(e,errc::invalid_graph,row,"endpoint response active row is absent");
      if(raw_pattern[size_t(row)]!=none)current=raw_pattern[size_t(row)];else raw_pattern[size_t(row)]=current;
      if(current==none)return fail(e,errc::invalid_graph,row,"endpoint response original-class expansion is incomplete");
    }
    for(size_t row=0;row<evaluated.raw_classes.size();++row){const auto cl=evaluated.raw_classes[row];
      if(!evaluated.take()||cl>=report.classes)return e.code!=errc::none?false:fail(e,errc::invalid_graph,cl,"endpoint response original class is absent");
      class_pattern[size_t(cl)]=raw_pattern[row];
    }
    uint64_t weight{};
    for(uint64_t cl=0;cl<report.classes;++cl){const auto* info=observed.class_info(cl);uint8_t mask{};
      if(!evaluated.take(2)||!info||!info->weight||!checked_add(weight,info->weight,weight)||
         !observed.mask(prepared.logical_leaf(prepared.leaves()[0]),info->representative_site,mask,e))
        return e.code!=errc::none?false:fail(e,errc::invalid_graph,cl,"endpoint response original descriptor is invalid");
      if(!mask||(mask&(mask-1)))return fail(e,errc::invalid_graph,cl,"endpoint response invariant observation is not concrete");
      cells[size_t(cl)]={cl,info->representative_site,info->weight,info->reference,mask};
      if(prepared.projected&&prepared.variable[size_t(cl)]&&class_pattern[size_t(cl)]==none)
        return fail(e,errc::invalid_graph,cl,"endpoint response lost an active original class");
    }
    if(weight!=report.original_columns)return fail(e,errc::invalid_graph,weight,"endpoint response original weights do not cover the reference");
    for(size_t site=0;site<sites.size();++site){const auto cl=observed.site_class(site+1);
      if(!evaluated.take())return false;
      if(cl>=report.classes||(!counts[size_t(cl)]&&cells[size_t(cl)].representative_site!=site+1)||
         !checked_add(counts[size_t(cl)],1,counts[size_t(cl)]))
        return fail(e,errc::invalid_graph,site+1,"endpoint response original column map is inconsistent");
      sites[site]=cl;
    }
    for(size_t cl=0;cl<cells.size();++cl){
      if(!evaluated.take())return false;
      if(counts[cl]!=cells[cl].weight)return fail(e,errc::invalid_graph,cl,"endpoint response class weights differ from original columns");
    }
    for(size_t index=0;index<batch.count;++index){const auto& row=batch.rows[index];++report.attempted;
      uint64_t copied_cells{};if(!checked_add(evaluated.slots,seen.size(),copied_cells))return fail(e,errc::overflow,index,"endpoint response topology extent overflows");
      if(!evaluated.take(copied_cells))return false;
      for(size_t i=0;i<evaluated.nodes.size();++i)evaluated.nodes[i]=i<row.node_count?row.nodes[i]:local_node{};
      uint64_t copied{};if(!checked_mul(row.node_count,sizeof(local_node),copied))return fail(e,errc::overflow,index,"endpoint topology copy count overflows");
      owner.note_copy(copied);for(auto& value:seen)value=0;evaluated.root=row.root;
      if(!evaluated.initialize_cache())return false;
      uint64_t leaves{};
      for(const auto id:evaluated.queue)if(!evaluated.nodes[size_t(id)].children){
        if(!evaluated.take())return false;const auto leaf=evaluated.nodes[size_t(id)].witness_leaf;
        const auto ordinal=evaluated.ordinals()[size_t(leaf)];
        if(ordinal>=seen.size()||seen[size_t(ordinal)])return fail(e,errc::invalid_graph,index,"endpoint response repeats or loses an original leaf");
        seen[size_t(ordinal)]=1;++leaves;
      }
      if(leaves!=seen.size()||evaluated.current_score!=row.contextual_total)
        return fail(e,errc::invalid_graph,index,"endpoint response recomputation disagrees with the delivered topology/Q");
      for(uint64_t cl=0;cl<report.classes;++cl){const auto p=class_pattern[size_t(cl)];
        if(!evaluated.take())return false;
        if(p!=none){
          if(p>=evaluated.patterns.size()||!evaluated.take(4))return e.code!=errc::none?false:fail(e,errc::invalid_graph,cl,"endpoint response compressed class is absent");
          uint8_t mask{};const auto bit=uint64_t{1}<<(p%64);
          for(unsigned s=0;s<4;++s)if(evaluated.mask_at(evaluated.root,s,p/64,false)&bit)mask|=uint8_t(1u<<s);
          if(!mask||mask>15)return fail(e,errc::invalid_graph,cl,"endpoint response root argmin mask is incomplete");
          cells[size_t(cl)].mask=mask;
        }
      }
      if(!checked_add(report.masks,report.classes,report.masks)||report.masks>capture.limits.max_masks)
        return fail(e,errc::resource_limit,report.masks,"endpoint response cumulative mask allowance exhausted");
      const native_context_response_view view{scope,&prepared.witness,&row,cells.data(),cells.size(),sites.data(),sites.size(),index,prepared.target,
        report.original_columns,evaluated.base_internal};
      error sink_error{};++report.sink_calls;
      if(!capture.sink(capture.context,view,sink_error)){
        e=sink_error.code==errc::none?error{errc::io,index,"endpoint response sink refused"}:sink_error;report.sink_error=e;return false;
      }
      ++report.captured;
    }
    return true;
  }();
  report.work=evaluation.work;report.owner_peak_bytes=owner.peak();report.scratch_peak_bytes=scratch.peak();
  report.owner_current_bytes=owner.current();report.scratch_current_bytes=scratch.current();
  report.owners_retired=!owner.current()&&!owner.scratch_current()&&!scratch.current()&&!scratch.scratch_current();
  report.copy_bytes=owner.tracked_copy_bytes();
  if(!checked_add(report.copy_bytes,scratch.tracked_copy_bytes(),report.copy_bytes))report.copy_bytes=none;
  report.cancelled=stop.stop_requested();report.completed=okay&&report.captured==report.requested&&report.owners_retired;
  if(!okay){report.refused=true;report.problem=e;report.invalid=e.code==errc::invalid_graph||e.code==errc::malformed||e.code==errc::overflow;}
  if(okay&&!report.owners_retired){report.invalid=report.refused=true;report.completed=false;fail(e,errc::invalid_graph,0,"endpoint response providers did not retire");report.problem=e;}
  report.total_ns=clock_ns()-began;return report.completed;
}
}
