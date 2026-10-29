#include "rs_root_responses.hpp"
#include "rs_sort_internal.hpp"

namespace ogi_phylo::rs_joint_detail {
bool root_responses::prepare(const rs_envelope_detail::query& grammar,const rs_envelope_detail::node& root,
    uint64_t classes,uint64_t width,uint64_t cell_limit,rs_envelope_detail::meter& work,rs_joint_metrics& report) noexcept {
  const auto begin=work.work,bytes_begin=memory_.scratch_current();
  const auto capacity_bytes=[&]() noexcept {
    const auto charge=memory_.scratch_current()-bytes_begin;
    if(charge>report.response_capacity_bytes)report.response_capacity_bytes=charge;
  };
  const bool prepared=[&]() noexcept {
    if(!work.take())return false;
    if(classes_||!classes||!width||!cell_limit||root.logical_leaf!=__UINT64_MAX__||!root.child_count||
       root.children_begin>grammar.children.size()||root.child_count>grammar.children.size()-root.children_begin||root.child_count>__SIZE_MAX__)
      return fail(work.err,errc::invalid_graph,0,"RS root response inputs are invalid");
    classes_=classes;width_=width;nodes_=grammar.nodes.size();
    if(!work.take(root.child_count)||!ids_.resize(size_t(root.child_count),work.err)){capacity_bytes();return false;}
    capacity_bytes();
    for(uint64_t at=0;at<root.child_count;++at){
      if(!work.take())return false;
      const auto id=grammar.children[size_t(root.children_begin+at)];
      if(!id||id>=nodes_)return fail(work.err,errc::invalid_graph,id,"RS cached root child ID is invalid");
      if(!checked_add(report.response_copy_bytes,sizeof(uint64_t),report.response_copy_bytes))
        return fail(work.err,errc::overflow,at,"RS root response copy counter overflows");
      ids_[size_t(at)]=id;memory_.note_copy(sizeof(uint64_t));
    }
    const auto compare=[](void* context,uint64_t a,uint64_t b,int& order,error&) noexcept {
      auto& meter=*static_cast<rs_envelope_detail::meter*>(context);
      if(!meter.take())return false;
      order=a<b?-1:a>b?1:0;return true;
    };
    if(!rs_sort_detail::sort_ids(ids_.data(),ids_.size(),compare,&work,work.err))return false;
    size_t unique{};
    for(size_t at=0;at<ids_.size();++at){
      if(!work.take())return false;
      if(!unique||ids_[unique-1]!=ids_[at])ids_[unique++]=ids_[at];
    }
    if(!unique)return fail(work.err,errc::invalid_graph,0,"RS cached root set is empty");
    if(!ids_.resize(unique,work.err))return false;
    report.response_forms=unique;
    capacity_classes_=cell_limit/unique;
    if(capacity_classes_>=classes_)capacity_classes_=classes_;
    else capacity_classes_-=capacity_classes_%width_;
    // A small retention policy can select no complete tile. All classes still
    // run directly; this is not a scientific-domain resource censor.
    if(!capacity_classes_){ids_=buffer<uint64_t>{memory_,true};return work.take(0);}
    uint64_t cells{};
    if(!checked_mul(unique,capacity_classes_,cells)||cells>__SIZE_MAX__)
      return fail(work.err,errc::overflow,0,"RS root response span overflows");
    if(!work.take(cells)||!values_.resize(size_t(cells),work.err)){capacity_bytes();return false;}
    capacity_bytes();report.response_capacity_cells=cells;
    return work.take(0);
  }();
  report.response_prepare_work+=work.work-begin;report.response_work+=work.work-begin;
  return prepared;
}

bool root_responses::geometry(uint64_t first,uint64_t count,uint64_t stride,
    const buffer<rs_envelope_detail::message>& plane,error& err) const noexcept {
  uint64_t cells{};
  if(stride!=width_||first>=classes_||first%width_||count!=(classes_-first<width_?classes_-first:width_)||
     !checked_mul(nodes_,stride,cells)||cells>plane.size())
    return fail(err,errc::invalid_graph,first,"RS cached root tile geometry changed");
  return true;
}

bool root_responses::restore(uint64_t first,uint64_t count,uint64_t stride,
    buffer<rs_envelope_detail::message>& plane,bool& hit,rs_envelope_detail::meter& work,rs_joint_metrics& report) noexcept {
  hit=false;const auto begin=work.work;
  const bool restored=[&]() noexcept {
    if(!work.take()||!geometry(first,count,stride,plane,work.err))return false;
    if(first>=capacity_classes_||first>=filled_)return true;
    if(count>filled_-first)return fail(work.err,errc::invalid_graph,first,"RS cached root tile is only partly filled");
    for(size_t row=0;row<ids_.size();++row)for(uint64_t column=0;column<count;++column){
      if(!work.take())return false;
      if(!checked_add(report.response_copy_bytes,sizeof(rs_envelope_detail::message),report.response_copy_bytes))
        return fail(work.err,errc::overflow,first+column,"RS root response copy counter overflows");
      plane[size_t(ids_[row]*stride+column)]=values_[size_t(uint64_t(row)*capacity_classes_+first+column)];
      memory_.note_copy(sizeof(rs_envelope_detail::message));
      ++report.response_restore_cells;
    }
    if(!work.take(0))return false;
    hit=true;++report.response_hit_tiles;return true;
  }();
  report.response_work+=work.work-begin;return restored;
}

bool root_responses::remember(uint64_t first,uint64_t count,uint64_t stride,
    const buffer<rs_envelope_detail::message>& plane,rs_envelope_detail::meter& work,rs_joint_metrics& report) noexcept {
  const auto begin=work.work;
  const bool retained=[&]() noexcept {
    if(!work.take()||!geometry(first,count,stride,plane,work.err))return false;
    if(first>=capacity_classes_)return true;
    if(first!=filled_||count>capacity_classes_-first)
      return fail(work.err,errc::invalid_graph,first,"RS root response fill order changed");
    for(size_t row=0;row<ids_.size();++row)for(uint64_t column=0;column<count;++column){
      if(!work.take())return false;
      const auto value=plane[size_t(ids_[row]*stride+column)];
      if(!value.states||value.states>15||value.minimum==rs_envelope_infinity)
        return fail(work.err,errc::invalid_graph,first+column,"RS cached root response is unavailable");
      if(!checked_add(report.response_copy_bytes,sizeof(rs_envelope_detail::message),report.response_copy_bytes))
        return fail(work.err,errc::overflow,first+column,"RS root response copy counter overflows");
      values_[size_t(uint64_t(row)*capacity_classes_+first+column)]=value;
      memory_.note_copy(sizeof(rs_envelope_detail::message));
      ++report.response_fill_cells;
    }
    if(!work.take(0))return false;
    filled_+=count;report.response_cached_classes=filled_;return true;
  }();
  report.response_work+=work.work-begin;return retained;
}
} // namespace ogi_phylo::rs_joint_detail
