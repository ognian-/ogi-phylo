#include "rs_selected_contexts_internal.hpp"
#include <ogi/external_id_index.hpp>
#include <ogi/fnv1a.hpp>
#include <ogi/storage_geometry.hpp>

namespace ogi_phylo::rs_context_detail {
namespace {
constexpr uint64_t none=__UINT64_MAX__,infinity=rs_envelope_infinity;

bool index_error(ogi::external_id_index_errc reason,meter& work) noexcept {
  if(reason==ogi::external_id_index_errc::visitor_rejected)return false;
  return fail(work.err,reason==ogi::external_id_index_errc::extent_overflow?errc::overflow:errc::invalid_graph,
    0,"RS selected-cut index is invalid");
}
bool probe_cut(const buffer<uint64_t>& slots,const buffer<uint64_t>& cuts,
    uint64_t cut,meter& work,ogi::external_id_index_position& out) noexcept {
  if(!work.take(sizeof cut))return false;
  const auto hash=ogi::fnv1a_fold(uint64_t{14695981039346656037ULL},cut);
  struct request {const buffer<uint64_t>& cuts;uint64_t cut;meter& work;} input{cuts,cut,work};
  const auto found=ogi::probe_external_ids({slots.data(),slots.size()},hash,
    {&input,[](void* opaque,uint64_t id) noexcept {
      using action=ogi::external_id_index_action;
      auto& value=*static_cast<request*>(opaque);
      if(!value.work.take())return action::reject;
      return id&&value.cuts[size_t(id-1)]==value.cut?action::match:action::next;
    }});
  if(!found)return index_error(found.error(),work);
  out=*found;return true;
}
bool child_message(const message& value,unsigned state,uint64_t& out,meter& work) noexcept {
  if(!work.take())return false;
  if(!value.states||value.states>15||value.minimum==infinity)
    return fail(work.err,errc::invalid_graph,0,"RS selected-cut child message is unavailable");
  return sum_cost(value.minimum,uint64_t(!(value.states&(1u<<state))),out,work.err);
}
bool transform(const cost_row& outside,cost_row& incoming,meter& work) noexcept {
  for(unsigned a=0;a<4;++a){
    incoming.cost[a]=infinity;
    for(unsigned t=0;t<4;++t){
      uint64_t value{};
      if(!work.take()||!sum_cost(outside.cost[t],uint64_t(a!=t),value,work.err))return false;
      if(value<incoming.cost[a])incoming.cost[a]=value;
    }
  }
  return true;
}
}

bool prepare_selected_contexts(const rs_fold& carrier,const uint64_t* fixed_cuts,
    size_t cut_count,memory_budget& scratch,rs_context_limits limits,
    buffer<rs_context_row>& rows,buffer<cost_row>& free_rows,buffer<uint16_t>& palettes,
    selected_context_metrics& report,error& err) noexcept {
  report={};err={};meter work{limits,report.work,report.cancelled,err};
  if(!work.take())return false;
  if(!carrier.usable())
    return fail(err,errc::invalid_graph,0,"RS selected-cut carrier is unavailable");
  if(carrier.metrics().root_union)
    return fail(err,errc::unsupported,0,"RS selected-cut contexts need an immutable fixed carrier");
  if(!cut_count||cut_count>=carrier.node_count()||!fixed_cuts||
     !rows.empty()||!free_rows.empty()||!palettes.empty())
    return fail(err,errc::invalid_graph,0,"RS selected-cut contexts need cuts and fresh output buffers");
  ogi::address_range cut_storage{};
  if(!ogi::checked_storage_range(fixed_cuts,cut_count,sizeof(uint64_t),alignof(uint64_t),cut_storage))
    return fail(err,errc::invalid_graph,0,"RS selected-cut descriptor span is invalid");
  const auto& observed=carrier.observations();const auto classes=observed.class_count();
  if(!classes||!limits.tile_classes)
    return fail(err,errc::invalid_graph,0,"RS selected-cut contexts need classes and positive tile width");
  if(classes>limits.max_classes)
    return fail(err,errc::resource_limit,classes,"RS selected-cut class limit reached");
  uint64_t row_count{},capture_bytes{};
  constexpr auto row_bytes=sizeof(rs_context_row)+sizeof(cost_row)+sizeof(uint16_t);
  if(!checked_mul(cut_count,classes,row_count)||row_count>__SIZE_MAX__/sizeof(rs_context_row)||
     row_count>__SIZE_MAX__/sizeof(cost_row)||row_count>__SIZE_MAX__/sizeof(uint16_t)||
     !checked_mul(row_count,row_bytes,capture_bytes))
    return fail(err,errc::overflow,0,"RS selected-cut output extent overflows");

  buffer<uint64_t> cuts{scratch,true},slots{scratch,true},node_cuts{scratch,true};
  size_t slot_count=16;
  while(slot_count/2<cut_count){
    if(!work.take())return false;
    if(slot_count>__SIZE_MAX__/sizeof(uint64_t)/2)
      return fail(err,errc::overflow,0,"RS selected-cut index extent overflows");
    slot_count*=2;
  }
  if(!work.take()||!cuts.resize(cut_count,err)||!work.take()||!slots.resize(slot_count,err))return false;
  for(size_t k=0;k<cut_count;++k){
    if(!work.take())return false;
    const auto cut=fixed_cuts[k];
    if(cut==carrier.root()||!carrier.node(cut))
      return fail(err,errc::invalid_graph,cut,"RS selected-cut context needs a proper existing cut");
    ogi::external_id_index_position position{};
    if(!probe_cut(slots,cuts,cut,work,position))return false;
    if(position.id)return fail(err,errc::invalid_graph,cut,"RS selected-cut context repeats a cut");
    if(!work.take(2))return false;
    cuts[k]=cut;slots[position.slot]=k+1;scratch.note_copy(2*sizeof(uint64_t));
  }
  fixed_tree tree{scratch};
  if(!prepare_tree(carrier,carrier.root(),cuts[0],tree,work))return false;
  if(!work.take()||!node_cuts.resize(tree.nodes.size(),err))return false;
  size_t found{};
  for(size_t node=0;node<tree.nodes.size();++node){
    if(!work.take())return false;
    ogi::external_id_index_position position{};
    if(!probe_cut(slots,cuts,tree.nodes[node].source,work,position))return false;
    if(position.id){
      if(!node)return fail(err,errc::invalid_graph,tree.nodes[node].source,"RS selected-cut root is not proper");
      if(!work.take())return false;
      node_cuts[node]=position.id;++found;scratch.note_copy(sizeof(uint64_t));
    }
  }
  if(found!=cut_count)return fail(err,errc::invalid_graph,0,"RS selected cut is outside the reachable fixed tree");
  const auto width=classes<limits.tile_classes?classes:limits.tile_classes;uint64_t cells{};
  if(!checked_mul(tree.nodes.size(),width,cells)||cells>__SIZE_MAX__/sizeof(message)||
     cells>__SIZE_MAX__/sizeof(cost_row)||cells>__SIZE_MAX__/sizeof(uint16_t)||
     width>__SIZE_MAX__/sizeof(cost_row))
    return fail(err,errc::overflow,0,"RS selected-cut tile extent overflows");
  buffer<message> plane{scratch,true};buffer<cost_row> selected{scratch,true};
  buffer<cost_row> fixed_outside{scratch,true},free_outside{scratch,true};
  buffer<uint16_t> masks{scratch,true};
  if(!work.take()||!plane.resize(size_t(cells),err)||
     !work.take()||!selected.resize(size_t(width),err)||
     !work.take()||!fixed_outside.resize(size_t(cells),err)||
     !work.take()||!free_outside.resize(size_t(cells),err)||
     !work.take()||!masks.resize(size_t(cells),err)||
     !work.take()||!rows.resize(size_t(row_count),err)||
     !work.take()||!free_rows.resize(size_t(row_count),err)||
     !work.take()||!palettes.resize(size_t(row_count),err))return false;

  for(uint64_t first=0;first<classes;){
    if(!work.take())return false;
    if(!checked_add(report.tiles,1,report.tiles))
      return fail(err,errc::overflow,first,"RS selected-cut tile counter overflows");
    const auto count=classes-first<width?classes-first:width;
    if(!inside_tile(carrier,observed,tree,first,count,width,plane,selected,work,report.node_class_cells))return false;
    for(size_t id=tree.nodes.size();id-- >0;){
      const auto& node=tree.nodes[id];
      for(uint64_t column=0;column<count;++column){
        if(!work.take())return false;
        uint16_t palette{};
        if(node.logical_leaf!=none){
          const auto mask=plane[size_t(id*width+column)].states;
          if(!mask||mask>15)return fail(err,errc::invalid_graph,node.source,"RS selected-cut leaf mask is invalid");
          palette=uint16_t(1u<<(mask-1));
        }else for(uint64_t side=0;side<node.child_count;++side){
          if(!work.take())return false;
          const auto child=tree.children[size_t(node.children_begin+side)];
          palette|=masks[size_t(child*width+column)];
        }
        if(!palette)return fail(err,errc::invalid_graph,node.source,"RS selected-cut mask palette is empty");
        masks[size_t(id*width+column)]=palette;
      }
    }
    for(size_t id=0;id<tree.nodes.size();++id){
      const auto& node=tree.nodes[id];
      for(uint64_t column=0;column<count;++column){
        if(!work.take())return false;
        const auto class_id=first+column;const auto* cls=observed.class_info(class_id);
        if(!cls||!cls->weight||cls->reference>3)
          return fail(err,errc::invalid_graph,class_id,"RS selected-cut global class is invalid");
        cost_row incoming{},free_incoming{},inside{};
        if(!id){
          for(unsigned a=0;a<4;++a){
            if(!work.take())return false;
            incoming.cost[a]=uint64_t(a!=cls->reference);
          }
        }else if(!transform(fixed_outside[size_t(id*width+column)],incoming,work)||
                 !transform(free_outside[size_t(id*width+column)],free_incoming,work))return false;
        if(node.logical_leaf!=none){
          const auto mask=plane[size_t(id*width+column)].states;
          for(unsigned a=0;a<4;++a){
            if(!work.take())return false;
            inside.cost[a]=(mask&(1u<<a))?0:infinity;
          }
        }else for(unsigned a=0;a<4;++a){
          for(uint64_t side=0;side<node.child_count;++side){
            const auto child=tree.children[size_t(node.children_begin+side)];uint64_t response{};
            if(!child_message(plane[size_t(child*width+column)],a,response,work)||
               !sum_cost(inside.cost[a],response,inside.cost[a],err))return false;
          }
        }
        if(node_cuts[id]){
          rs_context_row row{};row.class_id=class_id;row.representative_site=cls->representative_site;
          row.weight=cls->weight;row.reference=cls->reference;
          uint64_t identity=infinity,free_identity=infinity;
          for(unsigned a=0;a<4;++a){
            uint64_t value{},free_value{};
            if(!work.take(5)||!sum_cost(inside.cost[a],incoming.cost[a],value,err)||
               !sum_cost(inside.cost[a],free_incoming.cost[a],free_value,err))return false;
            if(value<identity)identity=value;
            if(free_value<free_identity)free_identity=free_value;
            row.identity_inside[a]=inside.cost[a];
            row.outside[a]=fixed_outside[size_t(id*width+column)].cost[a];row.incoming[a]=incoming.cost[a];
          }
          const auto& root=plane[size_t(column)];uint64_t baseline{};
          if(!work.take()||!sum_cost(root.minimum,uint64_t(!(root.states&(1u<<row.reference))),baseline,err))return false;
          if(identity!=baseline||free_identity!=root.minimum)
            return fail(err,errc::invalid_graph,class_id,"RS selected-cut fixed or free identity closure differs");
          if(!work.take(9))return false;
          uint64_t next_copy{},next_rows{};
          if(!checked_add(report.copy_bytes,row_bytes,next_copy)||
             !checked_add(report.rows_completed,1,next_rows))
            return fail(err,errc::overflow,class_id,"RS selected-cut capture counters overflow");
          const auto out=(node_cuts[id]-1)*classes+class_id;
          rows[size_t(out)]=row;free_rows[size_t(out)]=free_outside[size_t(id*width+column)];
          palettes[size_t(out)]=masks[size_t(id*width+column)];
          report.copy_bytes=next_copy;report.rows_completed=next_rows;
        }
        for(uint64_t side=0;side<node.child_count;++side){
          if(!work.take())return false;
          if(!checked_add(report.edge_class_cells,1,report.edge_class_cells))
            return fail(err,errc::overflow,class_id,"RS selected-cut edge counter overflows");
          const auto child=tree.children[size_t(node.children_begin+side)];
          for(unsigned a=0;a<4;++a){
            uint64_t response{};
            if(!child_message(plane[size_t(child*width+column)],a,response,work))return false;
            if(inside.cost[a]==infinity||inside.cost[a]<response)
              return fail(err,errc::invalid_graph,node.source,"RS selected-cut sibling subtraction is invalid");
            const auto siblings=inside.cost[a]-response;
            if(!work.take(2)||!sum_cost(incoming.cost[a],siblings,fixed_outside[size_t(child*width+column)].cost[a],err)||
               !sum_cost(free_incoming.cost[a],siblings,free_outside[size_t(child*width+column)].cost[a],err))return false;
          }
        }
      }
    }
    first+=count;
  }
  if(report.rows_completed!=row_count||report.copy_bytes!=capture_bytes)
    return fail(err,errc::invalid_graph,0,"RS selected-cut capture is incomplete");
  if(!work.take(0))return false;
  report.prepared=true;return true;
}

} // namespace ogi_phylo::rs_context_detail
