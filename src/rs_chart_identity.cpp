#include "rs_chart_identity_internal.hpp"

namespace ogi_phylo {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
bool fixed_children(const rs_fold& source,uint64_t id,uint64_t (&children)[2],uint64_t& count,error& err) noexcept {
  const auto* node=source.node(id);
  if(!node)return fail(err,errc::invalid_graph,id,"RS chart snapshot form is unavailable");
  if(node->logical_leaf!=none){count=0;return true;}
  if(node->partition_count!=1)return fail(err,errc::unsupported,id,"RS chart snapshot needs fixed binary forms");
  const auto* partition=source.partition(node->partitions_begin);
  if(!partition||partition->slot_count!=2)return fail(err,errc::unsupported,id,"RS chart snapshot form is not binary");
  for(unsigned s=0;s<2;++s){
    const auto* slot=source.slot(partition->slots_begin+s);
    if(!slot||slot->alternative_count!=1)return fail(err,errc::unsupported,id,"RS chart snapshot has form choices");
    children[s]=source.alternative(slot->alternatives_begin);
    if(children[s]>=id)return fail(err,errc::invalid_graph,id,"RS chart snapshot child order is invalid");
  }
  count=2;return true;
}
// The schema body below is compiled once for old chart and new builder
// archives. Each local binding preserves its own exact phase/I/O semantics.
struct identity_meter {
  rs_chart_identity_detail::codec& binding;error& err;
  struct {uint64_t identity_work{};} report;
  bool take(uint64_t amount,uint64_t&) noexcept {return binding.take(binding.context,amount);}
};
struct identity_stream {
  rs_chart_identity_detail::codec& binding;identity_meter meter;
  explicit identity_stream(rs_chart_identity_detail::codec& b) noexcept:binding{b},meter{b,*b.problem,{}}{}
  bool number(uint64_t& value,uint64_t&) noexcept {return binding.number(binding.context,value);}
  bool same(uint64_t value,uint64_t&) noexcept {return binding.same(binding.context,value);}
  bool bytes(byte_view value,uint64_t&) noexcept {return binding.bytes(binding.context,value);}
  bool named(byte_view value) noexcept {return binding.named(binding.context,value);}
  bool complete() noexcept {return binding.complete(binding.context);}
};
bool same_tree(const rs_fold& a,const rs_fold& b,identity_meter& meter) noexcept {
  if(a.node_count()!=b.node_count()||a.root()!=b.root())return fail(meter.err,errc::malformed,0,"RS chart alias tree dimensions differ");
  for(uint64_t id=0;id<a.node_count();++id){
    if(!meter.take(1,meter.report.identity_work))return false;
    uint64_t ac[2]{},bc[2]{},an{},bn{};
    if(!fixed_children(a,id,ac,an,meter.err)||!fixed_children(b,id,bc,bn,meter.err))return false;
    if(a.node(id)->logical_leaf!=b.node(id)->logical_leaf||an!=bn)
      return fail(meter.err,errc::malformed,id,"RS chart alias tree form differs");
    for(uint64_t c=0;c<an;++c){if(!meter.take(1,meter.report.identity_work))return false;
      if(ac[c]!=bc[c])return fail(meter.err,errc::malformed,id,"RS chart alias source coordinates differ");}
  }
  return true;
}
bool compact_masks(identity_stream& wire,const rs_fold& source,uint64_t site,uint8_t reference,uint64_t leaves) noexcept {
  auto& phase=wire.meter.report.identity_work;
  const auto reference_mask=uint8_t(uint8_t{1}<<reference);
  for(uint64_t first=0;first<leaves;){
    const auto remaining=leaves-first,width=remaining<64?remaining:uint64_t{64};
    uint8_t masks[64]{},encoded[65]{};uint64_t different{};
    for(uint64_t offset=0;offset<width;++offset){
      auto& mask=masks[size_t(offset)];
      if(!wire.meter.take(1,phase)||!source.mask(first+offset,site,mask,wire.meter.err))return false;
      if(!mask||mask>15)return fail(wire.meter.err,errc::invalid_graph,first+offset,"RS chart class mask is invalid");
      different+=uint64_t(mask!=reference_mask);
    }
    if(!wire.meter.take(1,phase))return false;
    size_t used=1;
    if(different){
      if(!wire.meter.take(width,phase))return false;
      if(2+2*different<1+width){
        encoded[0]=1;encoded[used++]=uint8_t(different);
        for(uint64_t offset=0;offset<width;++offset)if(masks[size_t(offset)]!=reference_mask){
          encoded[used++]=uint8_t(offset);encoded[used++]=masks[size_t(offset)];
        }
      }else{
        encoded[0]=2;
        for(uint64_t offset=0;offset<width;++offset)encoded[used++]=masks[size_t(offset)];
      }
    }
    // Compare the canonical expected packet; archive tags/counts/offsets
    // never become loop bounds or replace the actual observation source.
    if(!wire.bytes({encoded,used},phase))return false;
    first+=width;
  }
  return true;
}
bool observation_identity(identity_stream& wire,const rs_fold& source,bool compact) noexcept {
  auto& phase=wire.meter.report.identity_work;const auto& observations=source.observations();
  if(!wire.same(observations.leaf_count(),phase)||!wire.same(observations.site_count(),phase)||
     !wire.same(observations.class_count(),phase)||!wire.named(observations.reference_identity()))return false;
  for(uint64_t i=0;i<observations.leaf_count();++i)if(!wire.named(source.name(i)))return false;
  for(uint64_t site=1;site<=observations.site_count();++site){
    if(!wire.meter.take(1,phase))return false;
    const auto* cls=observations.class_info(observations.site_class(site));
    if(!cls||cls->reference>3)return fail(wire.meter.err,errc::invalid_graph,site,"RS chart reference site is invalid");
    const uint8_t state=cls->reference;if(!wire.bytes({&state,1},phase))return false;
  }
  for(uint64_t site=1;site<=observations.site_count();++site){
    const auto cls=observations.site_class(site);
    if(cls>=observations.class_count())return fail(wire.meter.err,errc::invalid_graph,site,"RS chart site class is invalid");
    if(!wire.same(cls,phase))return false;
  }
  uint64_t sites{};
  for(uint64_t c=0;c<observations.class_count();++c){
    const auto* cls=observations.class_info(c);
    if(!cls||!cls->weight||cls->reference>3||!cls->representative_site||cls->representative_site>observations.site_count()||
       !checked_add(sites,cls->weight,sites))return fail(wire.meter.err,errc::invalid_graph,c,"RS chart class record is invalid");
    if(!wire.same(cls->representative_site,phase)||!wire.same(cls->weight,phase)||!wire.same(cls->reference,phase))return false;
    if(compact){
      if(!compact_masks(wire,source,cls->representative_site,cls->reference,observations.leaf_count()))return false;
    }else{
      for(uint64_t leaf=0;leaf<observations.leaf_count();++leaf){
        uint8_t mask{};
        if(!wire.meter.take(1,phase)||!source.mask(leaf,cls->representative_site,mask,wire.meter.err))return false;
        if(!mask||mask>15)return fail(wire.meter.err,errc::invalid_graph,leaf,"RS chart class mask is invalid");
        if(!wire.bytes({&mask,1},phase))return false;
      }
    }
  }
  return sites==observations.site_count()||fail(wire.meter.err,errc::invalid_graph,sites,"RS chart pattern weights do not conserve sites");
}
bool snapshot_identity(identity_stream& wire,const rs_fold* const* sources,size_t count,uint64_t* aliases,bool compact) noexcept {
  auto& phase=wire.meter.report.identity_work;
  if(!wire.same(count,phase))return false;
  for(size_t i=0;i<count;++i){
    if(!wire.number(aliases[i],phase))return false;
    if(aliases[i]>i||aliases[size_t(aliases[i])]!=aliases[i])
      return fail(wire.meter.err,errc::malformed,i,"RS chart alias representative is not canonical");
  }
  if(!observation_identity(wire,*sources[0],compact))return false;
  for(size_t s=0;s<count;++s){
    const auto& source=*sources[s];
    if(!wire.same(source.node_count(),phase)||!wire.same(source.root(),phase))return false;
    for(uint64_t id=0;id<source.node_count();++id){
      uint64_t child[2]{},children{};
      if(!wire.meter.take(1,phase)||!fixed_children(source,id,child,children,wire.meter.err)||
         !wire.same(source.node(id)->logical_leaf,phase)||!wire.same(children,phase))return false;
      for(uint64_t c=0;c<children;++c)if(!wire.same(child[c],phase))return false;
    }
  }
  // Alias qualification never becomes authority before every source's exact
  // saved topology and observation compatibility have been checked.
  for(size_t i=0;i<count;++i)if(aliases[i]!=i&&!same_tree(*sources[i],*sources[size_t(aliases[i])],wire.meter))return false;
  return wire.complete();
}
}

namespace {
bool snapshot_selected(rs_chart_identity_detail::codec binding,const rs_fold* const* sources,
    size_t count,uint64_t* aliases,bool compact) noexcept {
  if(!binding.problem)return false;
  if(!binding.context||!binding.number||!binding.same||!binding.bytes||!binding.named||!binding.take||!binding.complete||
      !count||!sources||!aliases)return fail(*binding.problem,errc::invalid_graph,0,"invalid RS chart identity codec binding");
  identity_stream wire{binding};return snapshot_identity(wire,sources,count,aliases,compact);
}
}
bool rs_chart_identity_detail::snapshot(codec binding,const rs_fold* const* sources,size_t count,uint64_t* aliases) noexcept {
  return snapshot_selected(binding,sources,count,aliases,false);
}
bool rs_chart_identity_detail::snapshot_compact(codec binding,const rs_fold* const* sources,size_t count,uint64_t* aliases) noexcept {
  return snapshot_selected(binding,sources,count,aliases,true);
}
bool rs_chart_identity_detail::observation_snapshot(codec binding,const rs_fold& source,bool compact) noexcept {
  if(!binding.problem)return false;
  if(!binding.context||!binding.number||!binding.same||!binding.bytes||!binding.named||!binding.take||!binding.complete||
      !source.usable())return fail(*binding.problem,errc::invalid_graph,0,"invalid RS observation identity codec binding");
  identity_stream wire{binding};return observation_identity(wire,source,compact)&&wire.complete();
}

} // namespace ogi_phylo
