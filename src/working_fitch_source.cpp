#include "working_fitch_internal.hpp"
#include <time.h>

namespace ogi_phylo::working_fitch_detail {
namespace {
bool add(uint64_t& value,uint64_t count,error& err) noexcept {
  return checked_add(value,count,value)||fail(err,errc::overflow,count,"source cohort accounting overflows");
}
uint64_t now() noexcept {
  timespec value{};return !::clock_gettime(CLOCK_MONOTONIC,&value)?
    uint64_t(value.tv_sec)*1000000000ULL+uint64_t(value.tv_nsec):0;
}
uint64_t payload(uint64_t a,uint64_t count) noexcept {
  uint64_t bytes{};return checked_mul(count,sizeof(uint64_t),bytes)&&checked_add(a,bytes,a)?a:__UINT64_MAX__;
}
}
uint64_t scan_index::source_cohort::payload_bytes() const noexcept {
  const auto old=payload(payload(payload(0,ancestors.capacity()),parent_rows.capacity()),sites.capacity());
  const auto numeric=numeric_payload_bytes();return old>__UINT64_MAX__-numeric?__UINT64_MAX__:old+numeric;
}
bool scan_index::prepare_source(const working_tree& tree,const spr_result& move,const fitch_options& algorithm,
    memory_budget& memory,source_cohort& out,working_fitch_index_metrics& observed,error& err,
    ogi::stop_token stop,bool baseline_cut) const noexcept {
  if(!algorithm.source_removal_reuse||algorithm.trial_scoring!=fitch_trial_scoring::sparse){out.retire();return true;}
  const auto started=now();
  struct account {
    source_cohort& data;working_fitch_index_metrics& metrics;memory_budget& memory;uint64_t allocations,started;
    ~account(){const auto bytes=data.payload_bytes();if(bytes>metrics.source_workspace_bytes)metrics.source_workspace_bytes=bytes;
      const auto added=memory.allocation_count()-allocations;
      metrics.scratch_allocations=added>__UINT64_MAX__-metrics.scratch_allocations?__UINT64_MAX__:metrics.scratch_allocations+added;
      const auto ended=now();if(ended>=started){const auto elapsed=ended-started;
        metrics.source_prepare_ns=elapsed>__UINT64_MAX__-metrics.source_prepare_ns?__UINT64_MAX__:metrics.source_prepare_ns+elapsed;}}
  } accounting{out,observed,memory,memory.allocation_count(),started};
  if(!ready_||!epoch_||!source_||tree.source()!=source_||!tree.usable()||tree.trial_pending()==baseline_cut||
     preparation_algorithm_.trial_scoring!=fitch_trial_scoring::sparse||!sparse_.initialized()||
     sparse_.site_count()!=sites_.size()||move.removed_count>4||move.new_count>4)
    return fail(err,errc::invalid_graph,move.src,"source cohort needs its exact prepared sparse pending baseline");
  uint64_t one_pass{};
  if(!algorithm.tile_sites||sites_.size()>algorithm.max_active_sites)
    return fail(err,errc::invalid_graph,0,"scan Fitch query needs its own pending trial");
  if(!checked_mul(tree.live_node_count(),sites_.size(),one_pass)||one_pass>algorithm.max_node_site_work)
    return fail(err,errc::resource_limit,0,"scan Fitch trial exceeds one-pass node-site work limit");
  const auto key=[&](uint64_t id,uint64_t& row) noexcept {
    if(id>=dense_.size()||!dense_[size_t(id)])return fail(err,errc::invalid_graph,id,"source cohort endpoint is absent from baseline");
    row=dense_[size_t(id)]-1;return row<order_.size()||fail(err,errc::invalid_graph,id,"source cohort row exceeds baseline");
  };
  uint64_t source_row{},parent_row{},cut=spr_no_id;
  if(!key(move.src,source_row)||!key(move.old_parent,parent_row)||parents_[size_t(source_row)]!=move.old_parent)
    return fail(err,errc::invalid_graph,move.src,"source cohort cut differs from baseline parent");
  for(uint32_t i=0;i<move.removed_count;++i){const auto id=move.removed_edges[i];
    if(!add(observed.source_edge_visits,1,err))return false;
    if(id>=tree.edge_slots())return fail(err,errc::invalid_graph,id,"source cohort removed edge exceeds WORK");
    const auto& edge=tree.edge_at(id);
    if(edge.parent==move.old_parent&&edge.child==move.src){
      if(cut!=spr_no_id||edge.active!=baseline_cut)
        return fail(err,errc::invalid_graph,id,"source cohort cut edge has invalid unique lifetime");
      cut=id;
    }
  }
  const auto* parent=sparse_.row_at(size_t(parent_row));
  if(cut==spr_no_id||!parent||parent->leaf||move.suppressed!=(parent->degree==2)||
     (move.suppressed&&move.bridge_child==spr_no_id))
    return fail(err,errc::invalid_graph,move.old_parent,"source cohort suppression differs from baseline degree");
  observed.source_epoch=epoch_;
  if(out.ready&&out.index==this&&out.tree==&tree&&out.source==source_&&out.epoch==epoch_&&
     out.src==move.src&&out.parent==move.old_parent&&out.cut_edge==cut&&out.suppressed==move.suppressed&&
     out.bridge==move.bridge_child&&out.direct_cut==baseline_cut){
    return add(observed.source_cohort_hits,1,err);
  }
  if(out.ready&&!add(observed.source_cohort_rebinds,1,err))return false;
  out.retire();
  if(!add(observed.source_cohort_builds,1,err))return false;
  out.index=this;out.tree=&tree;out.source=source_;out.epoch=epoch_;out.src=move.src;
  out.parent=move.old_parent;out.cut_edge=cut;out.bridge=move.bridge_child;out.suppressed=move.suppressed;
  out.direct_cut=baseline_cut;
  const auto stopped=[&]() noexcept {
    if(!stop.stop_requested())return false;observed.query_cancelled=true;
    fail(err,errc::unsupported,move.src,"source removal preparation cancelled");return true;
  };
  const auto append=[&](buffer<uint64_t>& values,uint64_t value,size_t bound) noexcept {
    if(values.size()>=bound)return fail(err,errc::invalid_graph,values.size(),"source cohort exceeds exact baseline extent");
    if(values.size()==values.capacity()){
      const auto old=values.capacity();const auto next=old?(old>bound-old?bound:old*2):(bound<16?bound:size_t{16});
      if(!values.reserve(next,err))return false;
      const auto overlap=payload(out.payload_bytes(),old);
      if(overlap>observed.source_workspace_bytes)observed.source_workspace_bytes=overlap;
    }
    if(!values.push(value,err))return false;
    memory.note_copy(sizeof(uint64_t));return add(observed.source_copy_bytes,sizeof(uint64_t),err);
  };
  // Virtual/direct cuts consume a lazy numerical path. Generic begin_source
  // (baseline_cut=false) still builds the complete parallel closure below.
  if(!baseline_cut){
  // This is the removal-side closure in the IMMUTABLE baseline. The current
  // pending graft never supplies cached ancestor IDs or numerical responses.
  for(uint64_t id=move.old_parent;id!=spr_no_id;){
    if(stopped()||!add(observed.source_ancestor_visits,1,err))return false;
    uint64_t row{},next=spr_no_id;if(!key(id,row))return false;
    const auto parent_id=parents_[size_t(row)];if(parent_id!=spr_no_id&&!key(parent_id,next))return false;
    if(!append(out.ancestors,row,order_.size())||!append(out.parent_rows,next,order_.size()))return false;
    id=parent_id;
  }
  if(out.ancestors.empty()||out.ancestors[out.ancestors.size()-1]!=0)
    return fail(err,errc::invalid_graph,move.src,"source removal closure misses fixed UA");
  }
  const auto seed=[&](uint64_t id) noexcept {
    uint64_t row{};if(!key(id,row))return false;
    for(size_t i=0;i<out.seed_count;++i)if(out.seed_rows[i]==row)return true;
    if(out.seed_count==4)return fail(err,errc::invalid_graph,id,"source cohort exceeds fixed removal seed count");
    out.seed_rows[out.seed_count++]=row;memory.note_copy(sizeof(uint64_t));
    return add(observed.source_seed_rows,1,err)&&add(observed.source_copy_bytes,sizeof(uint64_t),err);
  };
  if(baseline_cut&&move.suppressed){
    // The suppressed local scalar is removed as a complete row sum. Only a
    // changed old-parent→bridge message can affect the surviving ancestors.
    if(!seed(move.old_parent)||!seed(move.bridge_child))return false;
  }else{
    if(!seed(move.src)||!seed(move.old_parent))return false;
    if(move.suppressed&&(!seed(move.bridge_child)||!seed(parents_[size_t(parent_row)])))return false;
  }
  size_t cursors[4]{};
  for(;;){
    if(stopped())return false;
    uint64_t site=spr_no_id;
    for(size_t i=0;i<out.seed_count;++i){const auto* row=sparse_.row_at(size_t(out.seed_rows[i]));
      if(!row)return fail(err,errc::invalid_graph,out.seed_rows[i],"source cohort seed row is unavailable");
      if(cursors[i]<row->cells.size()&&row->cells[cursors[i]].site<site)site=row->cells[cursors[i]].site;}
    if(site==spr_no_id)break;
    for(size_t i=0;i<out.seed_count;++i){const auto& cells=sparse_.row_at(size_t(out.seed_rows[i]))->cells;
      if(cursors[i]<cells.size()&&cells[cursors[i]].site==site){++cursors[i];if(!add(observed.source_seed_entries,1,err))return false;}}
    if(site>=sites_.size()||!append(out.sites,site,sites_.size())||!add(observed.source_seed_sites,1,err))return false;
  }
  out.ready=true;return true;
}

bool scan_index::query_lane::begin_source(const working_tree& tree,const spr_result& move,const fitch_options& algorithm,
    working_fitch_index_metrics& observed,error& err,ogi::stop_token stop,bool baseline_cut) const noexcept {
  if(!index_||tree_!=&tree||!memory_||epoch_!=index_->epoch_)return fail(err,errc::invalid_graph,0,"source cohort lane binding is unavailable or stale");
  if(algorithm.numeric_source_removal&&(!algorithm.source_removal_reuse||algorithm.trial_scoring!=fitch_trial_scoring::sparse))
    return fail(err,errc::invalid_graph,0,"numeric source reuse requires sparse structural cohorts");
  const auto all=scratch_.payload_bytes(),part=scratch_.cohort.payload_bytes();
  const auto other=all==__UINT64_MAX__||all<part?__UINT64_MAX__:all-part;
  bool okay=index_->prepare_source(tree,move,algorithm,*memory_,scratch_.cohort,observed,err,stop,baseline_cut);
  if(okay&&algorithm.numeric_source_removal)okay=index_->prepare_numeric_source(algorithm,*memory_,scratch_.cohort,
    scratch_.numeric_budget,observed,err,stop);
  if(!okay)scratch_.cohort.ready=scratch_.cohort.numeric_ready=false;
  const auto held=scratch_.cohort.payload_bytes(),numeric=scratch_.cohort.numeric_payload_bytes();
  const auto structural=held==__UINT64_MAX__||held<numeric?__UINT64_MAX__:held-numeric;
  const auto numeric_peak=structural>__UINT64_MAX__-observed.numeric_source_workspace_bytes?__UINT64_MAX__:
    structural+observed.numeric_source_workspace_bytes;
  if(numeric_peak>observed.source_workspace_bytes)observed.source_workspace_bytes=numeric_peak;
  const auto peak=other>__UINT64_MAX__-observed.source_workspace_bytes?__UINT64_MAX__:other+observed.source_workspace_bytes;
  if(peak>observed.query_workspace_bytes)observed.query_workspace_bytes=peak;
  return okay;
}
bool scan_index::query_lane::score_destination(const working_tree& tree,const spr_result& move,const fitch_options& algorithm,
    working_fitch_index_metrics& observed,uint64_t& score,uint64_t& ua,error& err,ogi::stop_token stop) const noexcept {
  if(!index_||tree_!=&tree||!memory_||epoch_!=index_->epoch_)return fail(err,errc::invalid_graph,0,"source destination lane binding is unavailable or stale");
  const auto* cohort=algorithm.source_removal_reuse&&algorithm.trial_scoring==fitch_trial_scoring::sparse?&scratch_.cohort:nullptr;
  if(cohort&&(!cohort->ready||cohort->index!=index_||cohort->tree!=&tree||cohort->epoch!=index_->epoch_||cohort->src!=move.src))
    return fail(err,errc::invalid_graph,move.src,"source destination has no current exact removal cohort");
  // Virtual/direct cohorts omit the eager closure and have their own scorer.
  if(cohort&&cohort->direct_cut)
    return fail(err,errc::invalid_graph,move.src,"generic pending scoring needs its full structural cohort");
  if(algorithm.numeric_source_removal&&(!cohort||!cohort->numeric_ready))
    return fail(err,errc::invalid_graph,move.src,"source destination has no current numerical removal forest");
  return index_->evaluate(tree,move,algorithm,*memory_,memory_==&index_->memory_,observed,score,ua,err,
    nullptr,nullptr,&scratch_,spr_no_id,spr_no_id,stop,cohort);
}
} // namespace ogi_phylo::working_fitch_detail
