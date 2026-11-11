#include "rs_fold_internal.hpp"
#include <ogi/external_id_index.hpp>

namespace ogi_phylo {
namespace {
bool union_index_failure(ogi::external_id_index_errc reason,error& err) noexcept {
  if(reason==ogi::external_id_index_errc::visitor_rejected)return false;
  const bool overflow=reason==ogi::external_id_index_errc::extent_overflow;
  return fail(err,overflow?errc::overflow:errc::invalid_graph,0,
    overflow?"RS union slot-index capacity overflows":"RS union slot index is invalid");
}
}
rs_form_ref rs_fold::root_form() const noexcept{return usable()?rs_form_ref{storage_.get(),storage_->root_}:rs_form_ref{};}
bool rs_fold::form_view(rs_form_ref ref,rs_form_view& out,error& err) const noexcept {
  const auto* owner=static_cast<const backing*>(ref.owner_);
  if(!owner||!owner->ready_||ref.id_>=owner->nodes_.size())return fail(err,errc::invalid_graph,0,"invalid borrowed RS form reference");
  const auto& node=owner->nodes_[size_t(ref.id_)];
  out=owner->union_root_?rs_form_view{owner->root_clade_,owner->root_partitions_.size(),__UINT64_MAX__}:
    rs_form_view{{owner,node.clade},node.partition_count,node.logical_leaf};return true;
}
bool rs_fold::partition_at(rs_form_ref ref,uint64_t ordinal,rs_partition_ref& out,error& err) const noexcept {
  rs_form_view view{};if(!form_view(ref,view,err))return false;
  if(ordinal>=view.partition_count)return fail(err,errc::invalid_graph,ordinal,"RS form partition index is invalid");
  const auto* owner=static_cast<const backing*>(ref.owner_);
  out=owner->union_root_?owner->root_partitions_[size_t(ordinal)]:
    rs_partition_ref{owner,owner->nodes_[size_t(ref.id_)].partitions_begin+ordinal};return true;
}
bool rs_fold::partition_view(rs_partition_ref ref,rs_partition_view& out,error& err) const noexcept {
  const auto* owner=static_cast<const backing*>(ref.owner_);
  if(!owner||!owner->ready_||ref.id_>=owner->partitions_.size())return fail(err,errc::invalid_graph,0,"invalid borrowed RS partition reference");
  out={owner->partitions_[size_t(ref.id_)].slot_count};return true;
}
bool rs_fold::slot_at(rs_partition_ref ref,uint64_t ordinal,rs_slot_ref& out,error& err) const noexcept {
  rs_partition_view view{};if(!partition_view(ref,view,err))return false;
  if(ordinal>=view.slot_count)return fail(err,errc::invalid_graph,ordinal,"RS partition slot index is invalid");
  const auto* owner=static_cast<const backing*>(ref.owner_);out={owner,owner->partitions_[size_t(ref.id_)].slots_begin+ordinal};return true;
}
bool rs_fold::slot_view(rs_slot_ref ref,rs_slot_view& out,error& err) const noexcept {
  const auto* owner=static_cast<const backing*>(ref.owner_);
  if(!owner||!owner->ready_||ref.id_>=owner->slots_.size())return fail(err,errc::invalid_graph,0,"invalid borrowed RS slot reference");
  const auto& slot=owner->slots_[size_t(ref.id_)];
  out={owner->union_root_?owner->slot_keys_[size_t(ref.id_)]:rs_clade_ref{owner,slot.clade},slot.alternative_count};return true;
}
bool rs_fold::alternative_at(rs_slot_ref ref,uint64_t ordinal,rs_form_ref& out,error& err) const noexcept {
  rs_slot_view view{};if(!slot_view(ref,view,err))return false;
  if(ordinal>=view.alternative_count)return fail(err,errc::invalid_graph,ordinal,"RS slot alternative index is invalid");
  const auto* owner=static_cast<const backing*>(ref.owner_);const auto index=owner->slots_[size_t(ref.id_)].alternatives_begin+ordinal;
  out=owner->union_root_?owner->qualified_alternatives_[size_t(index)]:rs_form_ref{owner,owner->alternatives_[size_t(index)]};return true;
}
bool rs_fold::begin_clade(rs_clade_ref ref,rs_clade_cursor& out,error& err) const noexcept {
  const auto* owner=static_cast<const backing*>(ref.owner_);
  if(!owner||!owner->ready_||owner->union_root_||!ref.key_.count)return fail(err,errc::invalid_graph,0,"invalid borrowed RS clade reference");
  out.owner_=owner;out.cursor_=owner->clades_.begin(ref.key_);return true;
}
bool rs_fold::next_clade(rs_clade_cursor& cursor,uint64_t& rank) const noexcept {
  const auto* owner=static_cast<const backing*>(cursor.owner_);return owner&&owner->ready_&&owner->clades_.next(cursor.cursor_,rank);
}
bool rs_fold::union_from(const rs_fold& left,const rs_fold& right,const load_options& output,memory_budget& query,
    rs_union_limits limits,rs_union_metrics& report,error& err) noexcept {
  report={};
  if(attempted_){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS union owner initialized twice");}
  attempted_=true;
  const auto take=[&](uint64_t count) noexcept {
    if(count>limits.work.max_work-report.work)return fail(err,errc::resource_limit,report.work,"RS root-union work limit reached");
    report.work+=count;return true;
  };
  const bool completed=[&]() noexcept {
    if(output.root_boundary.storage||output.root_boundary.genome.id||output.root_boundary.genome.count)
      return fail(err,errc::unsupported,0,"RS root union retains the original fixed-reference UA");
    if(!left.compatible_with(right,query,limits.work,report.compatibility,err)){
      report.work=report.compatibility.work;return false;}
    report.work=report.compatibility.work;
    if(!report.compatibility.compatible)return fail(err,errc::unsupported,0,"RS root union requires compatible names, references, masks and policy");
    if(left.shares_backing(right)||left.observations().leaf_count()==1){
      if(!storage_.try_share_from(left.storage_))return fail(err,errc::overflow,0,"RS union shared reference count overflows");
      report.shared_fast_path=true;
      report.parent_depth=storage_->depth_;report.root_partitions=storage_->metrics_.root_partitions;
      report.root_slots=storage_->metrics_.root_slots;report.root_alternatives=storage_->metrics_.root_alternatives;return true;
    }
    uint64_t depth{};const auto parent_depth=left.storage_->depth_>right.storage_->depth_?left.storage_->depth_:right.storage_->depth_;
    if(!checked_add(parent_depth,1,depth))return fail(err,errc::overflow,0,"RS retained union depth overflows");
    if(depth>64||depth>limits.max_depth)return fail(err,errc::resource_limit,depth,"RS retained union depth limit reached");
    if(!output.memory||output.memory==&query||output.memory==left.storage_->memory_||output.memory==right.storage_->memory_||
       output.memory==left.storage_->observation_owner_->memory_||output.memory==right.storage_->observation_owner_->memory_)
      return fail(err,errc::invalid_graph,0,"RS union needs a distinct private output budget");
    auto* allocation=output.memory->allocate(sizeof(backing),err);if(!allocation)return false;
    storage_.reset_adopt(::new(allocation) backing{});storage_->memory_=output.memory;storage_->union_root_=true;
    storage_->depth_=depth;storage_->observation_owner_=left.storage_->observation_owner_;
    storage_->force_collisions_=left.storage_->force_collisions_||right.storage_->force_collisions_;
    storage_->nodes_=buffer<rs_fold_node>{*output.memory};storage_->partitions_=buffer<rs_fold_partition>{*output.memory};
    storage_->slots_=buffer<rs_fold_slot>{*output.memory};storage_->root_partitions_=buffer<rs_partition_ref>{*output.memory};
    storage_->slot_keys_=buffer<rs_clade_ref>{*output.memory};storage_->qualified_alternatives_=buffer<rs_form_ref>{*output.memory};
    rs_form_view lv{},rv{};if(!form_view(left.root_form(),lv,err)||!form_view(right.root_form(),rv,err))return false;
    if(!lv.partition_count||!rv.partition_count)return fail(err,errc::invalid_graph,0,"non-singleton RS union root needs partitions");
    storage_->root_clade_=lv.clade;
    if(!storage_->nodes_.push({{},0,0,__UINT64_MAX__},err))return false;
    report.parent_depth=depth;
    const auto equal_clades=[&](rs_clade_ref a,rs_clade_ref b,bool& equal) noexcept {
      if(!take(1))return false;
      equal=false;
      if(a.key_.count!=b.key_.count)return true;
      if(a.owner_==b.owner_&&a.key_.id==b.key_.id){equal=true;return true;}
      rs_clade_cursor ac{},bc{};if(!begin_clade(a,ac,err)||!begin_clade(b,bc,err))return false;
      for(;;){if(!take(1))return false;
      uint64_t av{},bv{};
        const bool ar=next_clade(ac,av),br=next_clade(bc,bv);
        if(ar!=br)return true;
        if(!ar){equal=true;return true;}if(av!=bv)return true;
      }
    };
    const auto equal_partitions=[&](rs_partition_ref a,rs_partition_ref b,bool& equal) noexcept {
      if(!take(1))return false;
      equal=false;rs_partition_view av{},bv{};
      if(!partition_view(a,av,err)||!partition_view(b,bv,err))return false;
      if(av.slot_count!=bv.slot_count)return true;
      for(uint64_t i=0;i<av.slot_count;++i){rs_slot_ref as{},bs{};rs_slot_view ak{},bk{};
        if(!slot_at(a,i,as,err)||!slot_at(b,i,bs,err)||!slot_view(as,ak,err)||!slot_view(bs,bk,err))return false;
        bool same{};if(!equal_clades(ak.clade,bk.clade,same))return false;
        if(!same)return true;
      }equal=true;return true;
    };
    const auto merge_partition=[&](rs_partition_ref a,rs_partition_ref b) noexcept {
      rs_partition_view part{};if(!partition_view(a,part,err))return false;
      const auto begin=storage_->slots_.size();
      for(uint64_t i=0;i<part.slot_count;++i){
        if(!take(1))return false;
        rs_slot_ref as{},bs{};rs_slot_view av{},bv{};
        if(!slot_at(a,i,as,err)||!slot_at(b,i,bs,err)||!slot_view(as,av,err)||!slot_view(bs,bv,err))return false;
        uint64_t count{};if(!checked_add(av.alternative_count,bv.alternative_count,count)||count>__SIZE_MAX__/2)
          return fail(err,errc::overflow,i,"RS union slot-alternative span overflows");
        size_t capacity=16;while(capacity<size_t(count)*2){
          if(capacity>__SIZE_MAX__/2)return fail(err,errc::overflow,i,"RS union slot-index capacity overflows");
          capacity*=2;}
        buffer<uint64_t> seen{query,true};if(!seen.resize(capacity,err))return false;
        const auto first=storage_->qualified_alternatives_.size();
        for(unsigned side=0;side<2;++side){const auto input=side?bs:as;const auto total=side?bv.alternative_count:av.alternative_count;
          for(uint64_t j=0;j<total;++j){
            if(!take(1))return false;
            rs_form_ref form{};if(!alternative_at(input,j,form,err))return false;
            uint64_t hash=uint64_t(reinterpret_cast<uintptr_t>(form.owner_));
            hash^=form.id_+0x9e3779b97f4a7c15ULL+(hash<<6)+(hash>>2);
            if(storage_->force_collisions_)hash=1;
            struct alternative_request {
              decltype(take)& charge;const buffer<rs_form_ref>& alternatives;rs_form_ref form;
            } request{take,storage_->qualified_alternatives_,form};
            const auto position=ogi::probe_external_ids({seen.data(),seen.size()},hash,
              {&request,[](void* context,uint64_t id) noexcept {
                using action=ogi::external_id_index_action;
                auto& value=*static_cast<alternative_request*>(context);if(!id)return action::next;
                if(!value.charge(1))return action::reject;
                return value.alternatives[size_t(id-1)]==value.form?action::match:action::next;
              }});
            if(!position)return union_index_failure(position.error(),err);
            if(position->id)continue;
            if(!storage_->qualified_alternatives_.push(form,err))return false;
            output.memory->note_copy(sizeof(rs_form_ref));seen[position->slot]=storage_->qualified_alternatives_.size();
          }
        }
        if(!storage_->slot_keys_.push(av.clade,err)||
           !storage_->slots_.push({{},first,storage_->qualified_alternatives_.size()-first},err))return false;
      }
      const auto id=storage_->partitions_.size();
      if(!storage_->partitions_.push({begin,part.slot_count},err)||!storage_->root_partitions_.push({storage_.get(),id},err))return false;
      return true;
    };
    if(rv.partition_count>__SIZE_MAX__)return fail(err,errc::overflow,0,"RS root partition span overflows");
    buffer<uint8_t> used{query,true};if(!used.resize(size_t(rv.partition_count),err))return false;
    for(uint64_t i=0;i<lv.partition_count;++i){
      if(!take(1))return false;
      rs_partition_ref a{};if(!partition_at(left.root_form(),i,a,err))return false;
      uint64_t match=__UINT64_MAX__;rs_partition_ref b{};
      for(uint64_t j=0;j<rv.partition_count;++j){
        if(!take(1))return false;
        if(used[size_t(j)])continue;
        if(!partition_at(right.root_form(),j,b,err))return false;
        bool same{};if(!equal_partitions(a,b,same))return false;
        if(same){match=j;break;}
      }
      if(match==__UINT64_MAX__){if(!storage_->root_partitions_.push(a,err))return false;}
      else {used[size_t(match)]=1;
        if(a==b){if(!storage_->root_partitions_.push(a,err))return false;}
        else if(!merge_partition(a,b))return false;
      }
    }
    for(uint64_t j=0;j<rv.partition_count;++j)if(!used[size_t(j)]){
      if(!take(1))return false;
      rs_partition_ref b{};
      if(!partition_at(right.root_form(),j,b,err)||!storage_->root_partitions_.push(b,err))return false;
    }
    report.root_partitions=storage_->root_partitions_.size();
    for(const auto ref:storage_->root_partitions_){
      if(!take(1))return false;
      const auto* owner=static_cast<const backing*>(ref.owner_);
      const auto& part=owner->partitions_[size_t(ref.id_)];
      if(!checked_add(report.root_slots,part.slot_count,report.root_slots))return fail(err,errc::overflow,0,"RS root slot count overflows");
      for(uint64_t i=0;i<part.slot_count;++i){if(!take(1))return false;
        if(!checked_add(report.root_alternatives,owner->slots_[size_t(part.slots_begin+i)].alternative_count,report.root_alternatives))
          return fail(err,errc::overflow,0,"RS root alternative count overflows");}
    }
    if(left.storage_->references_==__UINT64_MAX__||right.storage_->references_==__UINT64_MAX__)
      return fail(err,errc::overflow,0,"RS union parent reference count overflows");
    backing_owner left_parent,right_parent;
    if(!left_parent.try_share_from(left.storage_)||!right_parent.try_share_from(right.storage_))
      return fail(err,errc::overflow,0,"RS union parent reference count overflows");
    storage_->parents_[0]=ogi::move(left_parent);storage_->parents_[1]=ogi::move(right_parent);storage_->root_=0;
    storage_->nodes_[0].partition_count=storage_->root_partitions_.size();
    storage_->metrics_.normalization=left.metrics().normalization==right.metrics().normalization?
      left.metrics().normalization:rs_normalization::explicit_binary;
    storage_->metrics_.nodes=storage_->nodes_.size();storage_->metrics_.partitions=storage_->partitions_.size();
    storage_->metrics_.slots=storage_->slots_.size();storage_->metrics_.alternatives=storage_->qualified_alternatives_.size();
    storage_->metrics_.observations=storage_->observation_owner_->metrics_.observations;
    storage_->metrics_.logical_leaves=observations().leaf_count();storage_->metrics_.classes=observations().class_count();
    storage_->metrics_.work=report.work;storage_->metrics_.direct_parents=2;storage_->metrics_.parent_depth=depth;
    storage_->metrics_.root_partitions=report.root_partitions;storage_->metrics_.root_slots=report.root_slots;
    storage_->metrics_.root_alternatives=report.root_alternatives;
    storage_->metrics_.prepared=true;storage_->metrics_.status=rs_status::ready;storage_->metrics_.root_union=true;
    storage_->ready_=true;report.direct_parents=2;
    return true;
  }();
  report.prepared=completed;report.status=completed?rs_status::ready:
    err.code==errc::resource_limit?rs_status::incomplete:err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
  if(storage_&&!report.shared_fast_path){
    report.local_nodes=storage_->nodes_.size();report.local_partitions=storage_->partitions_.size();
    report.local_slots=storage_->slots_.size();report.local_alternatives=storage_->qualified_alternatives_.size();
    if(!completed){storage_->observation_owner_=nullptr;storage_->metrics_.status=report.status;}
  }
  return completed;
}
} // namespace ogi_phylo
