#include "rs_context_internal.hpp"
#include "rs_clade_remap_internal.hpp"
#include <ogi/external_id_index.hpp>
#include <ogi/fallible_sort_u64.hpp>

namespace ogi_phylo::rs_context_detail {
namespace {
constexpr uint64_t none=__UINT64_MAX__,infinity=rs_envelope_infinity;
uint64_t source_hash(uint64_t value) noexcept {
  value=(value^(value>>30))*uint64_t{0xbf58476d1ce4e5b9ULL};
  value=(value^(value>>27))*uint64_t{0x94d049bb133111ebULL};
  return value^(value>>31);
}
bool source_index_failure(ogi::external_id_index_errc reason,meter& work) noexcept {
  if(reason==ogi::external_id_index_errc::visitor_rejected)return false;
  const bool overflow=reason==ogi::external_id_index_errc::extent_overflow;
  return fail(work.err,overflow?errc::overflow:errc::invalid_graph,0,
    overflow?"RS context source index overflows":"RS context source index is invalid");
}
bool grow_source_index(fixed_tree& tree,meter& work) noexcept {
  const auto old=tree.members.size();
  if(old>__SIZE_MAX__/2)return fail(work.err,errc::overflow,0,"RS context source index overflows");
  const auto capacity=old?old*2:size_t{16};
  if(!tree.members.resize(capacity,work.err))return false;
  for(size_t i=0;i<old;++i){if(!work.take())return false;tree.members[i]=0;}
  for(size_t id=0;id<tree.nodes.size();++id){
    const auto position=ogi::probe_external_ids({tree.members.data(),tree.members.size()},source_hash(tree.nodes[id].source),
      {&work,[](void* context,uint64_t) noexcept {
        using action=ogi::external_id_index_action;
        return static_cast<meter*>(context)->take()?action::next:action::reject;
      }});
    if(!position)return source_index_failure(position.error(),work);
    tree.members[position->slot]=id+1;
  }
  return true;
}
bool sort_members(buffer<uint64_t>& values,meter& work) noexcept {
  const auto compare=[](void* context,uint64_t a,uint64_t b,int& order) noexcept {
    if(!static_cast<meter*>(context)->take())return false;
    order=a<b?-1:a>b?1:0;return true;
  };
  if(!ogi::controlled_fallible_sort_u64(values.data(),values.size(),compare,&work,
      {&work,[](void* context,ogi::u64_sort_swap_kind) noexcept {
        return static_cast<meter*>(context)->take();
      },nullptr}))return false;
  for(size_t i=1;i<values.size();++i){
    if(!work.take())return false;
    if(values[i-1]==values[i])return fail(work.err,errc::invalid_graph,i,"RS context fixed leaves repeat a canonical rank");
  }
  return true;
}
}

bool meter::take(uint64_t count) noexcept {
  if(limits.cancellation.stop_requested()){
    cancelled=true;return fail(err,errc::resource_limit,work,"RS context cancelled");
  }
  if(work>limits.work.max_work||count>limits.work.max_work-work)
    return fail(err,errc::resource_limit,work,"RS context work limit reached");
  work+=count;return true;
}
bool sum_cost(uint64_t a,uint64_t b,uint64_t& out,error& err) noexcept {
  if(a==infinity||b==infinity){out=infinity;return true;}
  if(!checked_add(a,b,out)||out==infinity)
    return fail(err,errc::overflow,0,"RS context finite cost overflows");
  return true;
}

bool remap_clade(const rs_fold& before,uint64_t cut,const rs_fold& after,uint64_t& mapped,
    rs_context_limits limits,uint64_t& spent,bool& cancelled,error& err) noexcept {
  mapped=none;meter work{limits,spent,cancelled,err};const auto* original=before.node(cut);
  if(!original||!after.usable())return fail(err,errc::invalid_graph,cut,"RS exact clade remap source is unavailable");
  for(uint64_t id=0;id<after.node_count();++id){
    if(!work.take())return false;
    const auto* node=after.node(id);if(node->clade.count!=original->clade.count)continue;
    auto a=before.begin_clade(cut),b=after.begin_clade(id);bool equal=true;
    for(;;){
      if(!work.take())return false;
      uint64_t x{},y{};const bool have_x=before.next_clade(a,x),have_y=after.next_clade(b,y);
      if(have_x!=have_y||(have_x&&x!=y)){equal=false;break;}
      if(!have_x)break;
    }
    if(equal){
      if(mapped!=none)return fail(err,errc::invalid_graph,id,"RS exact clade remap is ambiguous");
      mapped=id;
    }
  }
  return true;
}

bool prepare_tree(const rs_fold& source,uint64_t root_source,uint64_t selected_cut,
    fixed_tree& tree,meter& work) noexcept {
  tree.nodes.clear();tree.children.clear();tree.members.clear();tree.cut=none;
  if(!work.take(0))return false;
  if(!source.usable())return fail(work.err,errc::invalid_graph,0,"RS context needs a ready fixed carrier");
  if(source.metrics().root_union)return fail(work.err,errc::unsupported,0,"RS context requires a fixed display, not union choices");
  const auto source_count=source.node_count();
  if(root_source>=source_count||selected_cut>=source_count||selected_cut>root_source)
    return fail(work.err,errc::invalid_graph,selected_cut,"RS context fixed subtree or cut is invalid");
  if(!tree.nodes.push({root_source,none,none,0,0,root_source==selected_cut},work.err)||
     !grow_source_index(tree,work))return false;
  // During compilation members is a source-ID index rebuilt from stable node
  // records. It never allocates a dense map of the full candidate carrier.
  for(size_t id=0;id<tree.nodes.size();++id){
    if(!work.take())return false;
    auto current=tree.nodes[id];const auto* node=source.node(current.source);
    if(!node)return fail(work.err,errc::invalid_graph,current.source,"RS context fixed form is invalid");
    current.logical_leaf=node->logical_leaf;current.children_begin=tree.children.size();
    if(current.source==selected_cut)tree.cut=id;
    if(current.logical_leaf!=none){
      if(node->partition_count||current.logical_leaf>=source.observations().leaf_count())
        return fail(work.err,errc::invalid_graph,current.source,"RS context terminal metadata is invalid");
    }else{
      if(node->partition_count!=1)
        return fail(work.err,errc::unsupported,current.source,"RS context inner form is not one fixed partition");
      const auto* partition=source.partition(node->partitions_begin);
      if(!partition||!partition->slot_count)
        return fail(work.err,errc::invalid_graph,current.source,"RS context fixed partition is invalid");
      for(uint64_t s=0;s<partition->slot_count;++s){
        if(!work.take())return false;
        uint64_t slot_id{};
        if(!checked_add(partition->slots_begin,s,slot_id))
          return fail(work.err,errc::overflow,current.source,"RS context fixed slot span overflows");
        const auto* slot=source.slot(slot_id);
        if(!slot||slot->alternative_count!=1)
          return fail(work.err,errc::unsupported,current.source,"RS context slot is not one fixed alternative");
        const auto child_source=source.alternative(slot->alternatives_begin);
        if(child_source>=source_count||child_source>=current.source)
          return fail(work.err,errc::invalid_graph,current.source,"RS context child is not before its parent");
        if(tree.nodes.size()>=source_count)
          return fail(work.err,errc::invalid_graph,child_source,"RS context fixed subtree exceeds its source");
        if(tree.nodes.size()>=tree.members.size()/2&&!grow_source_index(tree,work))return false;
        struct source_request {const fixed_tree& tree;meter& work;uint64_t source;} request{tree,work,child_source};
        const auto position=ogi::probe_external_ids({tree.members.data(),tree.members.size()},source_hash(child_source),
          {&request,[](void* context,uint64_t id) noexcept {
            using action=ogi::external_id_index_action;
            auto& value=*static_cast<source_request*>(context);
            if(!value.work.take())return action::reject;
            return id&&value.tree.nodes[size_t(id-1)].source==value.source?action::match:action::next;
          }});
        if(!position)return source_index_failure(position.error(),work);
        if(position->id)
          return fail(work.err,errc::invalid_graph,child_source,"RS context fixed child has multiple incoming edges");
        const auto child=tree.nodes.size();
        if(!tree.nodes.push({child_source,id,none,0,0,current.selected||child_source==selected_cut},work.err))return false;
        tree.members[position->slot]=child+1;
        if(!tree.children.push(child,work.err))return false;
      }
    }
    current.child_count=tree.children.size()-current.children_begin;tree.nodes[id]=current;
  }
  if(tree.cut==none)return fail(work.err,errc::invalid_graph,selected_cut,"RS context cut is outside its fixed subtree");
  if(tree.children.size()!=tree.nodes.size()-1)
    return fail(work.err,errc::invalid_graph,0,"RS context fixed subtree is not a tree");
  tree.members.clear();
  for(const auto& node:tree.nodes){
    if(!work.take())return false;
    if(node.selected&&node.logical_leaf!=none&&!tree.members.push(node.logical_leaf,work.err))return false;
  }
  if(tree.members.empty())return fail(work.err,errc::invalid_graph,selected_cut,"RS context selected clade has no leaves");
  if(!sort_members(tree.members,work))return false;
  const auto* selected=source.node(selected_cut);
  if(!selected||tree.members.size()!=selected->clade.count)
    return fail(work.err,errc::invalid_graph,selected_cut,"RS context selected leaves disagree with its clade");
  return work.take(0);
}

bool fixed_members(const fixed_tree& tree,uint64_t cut,buffer<uint64_t>& members,memory_budget& query,meter& work) noexcept {
  members.clear();buffer<uint64_t> pending{query,true};uint64_t visited{};
  if(!pending.push(cut,work.err))return false;
  query.note_copy(sizeof(uint64_t));
  while(!pending.empty()){
    if(!work.take())return false;
    const auto id=pending[pending.size()-1];pending.pop();
    if(id>=tree.nodes.size()||visited++>=tree.nodes.size())
      return fail(work.err,errc::invalid_graph,id,"RS paired context member traversal is invalid");
    const auto& node=tree.nodes[size_t(id)];
    if(node.logical_leaf!=none){
      if(!members.push(node.logical_leaf,work.err))return false;
      query.note_copy(sizeof(uint64_t));
    }else{
      if(node.children_begin>tree.children.size()||node.child_count>tree.children.size()-node.children_begin)
        return fail(work.err,errc::invalid_graph,id,"RS paired context member children are invalid");
      for(uint64_t c=0;c<node.child_count;++c){
        if(!work.take()||!pending.push(tree.children[size_t(node.children_begin+c)],work.err))return false;
        query.note_copy(sizeof(uint64_t));
      }
    }
  }
  return sort_members(members,work);
}

static bool inside_tile_selected(const rs_fold& mask_owner,const rs_tree& global_classes,const fixed_tree& tree,
    uint64_t first_class,uint64_t count,uint64_t stride,ogi::span<message> plane,
    buffer<cost_row>& selected_inside,buffer<cost_row>* second_inside,uint64_t second_cut,
    uint64_t* second_rows,meter& work,uint64_t& node_class_cells,
    const ogi::span<const uint64_t>* global_ids=nullptr) noexcept {
  if(!work.take(0))return false;
  if(!mask_owner.usable()||!global_classes.usable()||tree.nodes.empty()||tree.cut>=tree.nodes.size())
    return fail(work.err,errc::invalid_graph,0,"RS context inside inputs are unavailable");
  const auto class_limit=global_ids?uint64_t(global_ids->size()):global_classes.class_count();
  if((global_ids&&global_ids->size()&&!global_ids->data)||
     first_class>class_limit||count>class_limit-first_class||count>stride)
    return fail(work.err,errc::invalid_graph,first_class,"RS context inside class span is invalid");
  if(!count)return true;
  uint64_t cells{};
  if(!checked_mul(tree.nodes.size(),stride,cells)||cells>__SIZE_MAX__)
    return fail(work.err,errc::overflow,0,"RS context inside plane span overflows");
  if(!plane.data||plane.size()<cells||selected_inside.size()<stride)
    return fail(work.err,errc::invalid_graph,0,"RS context inside buffers are too small");
  if(second_inside&&(!second_rows||second_inside->size()<stride||second_cut>=tree.nodes.size()||second_cut==tree.cut))
    return fail(work.err,errc::invalid_graph,second_cut,"RS paired context second raw rows are invalid");
  // Breadth-first compilation gives every child a larger local index.
  for(size_t id=tree.nodes.size();id-- >0;){
    const auto& node=tree.nodes[id];
    if(node.children_begin>tree.children.size()||node.child_count>tree.children.size()-node.children_begin)
      return fail(work.err,errc::invalid_graph,node.source,"RS context inside child span is invalid");
    if((node.logical_leaf!=none&&node.child_count)||(node.logical_leaf==none&&!node.child_count))
      return fail(work.err,errc::invalid_graph,node.source,"RS context inside form kind is invalid");
    for(uint64_t column=0;column<count;++column){
      if(!work.take())return false;
      if(!checked_add(node_class_cells,1,node_class_cells))
        return fail(work.err,errc::overflow,node.source,"RS context inside cell counter overflows");
      if(global_ids&&!work.take())return false;
      const auto class_id=global_ids?(*global_ids)[size_t(first_class+column)]:first_class+column;
      const auto* cls=global_classes.class_info(class_id);
      if(!cls)return fail(work.err,errc::invalid_graph,class_id,"RS context global class is invalid");
      cost_row inside{};for(unsigned state=0;state<4;++state)inside.cost[state]=infinity;
      if(node.logical_leaf!=none){
        uint8_t allowed{};if(!mask_owner.mask(node.logical_leaf,cls->representative_site,allowed,work.err))return false;
        if(!allowed||allowed>15)return fail(work.err,errc::invalid_graph,node.source,"RS context observation mask is invalid");
        for(unsigned state=0;state<4;++state)if(allowed&(1u<<state))inside.cost[state]=0;
      }else{
        for(unsigned state=0;state<4;++state){
          uint64_t cost{};
          for(uint64_t c=0;c<node.child_count;++c){
            if(!work.take())return false;
            const auto child=tree.children[size_t(node.children_begin+c)];
            if(child<=id||child>=tree.nodes.size())
              return fail(work.err,errc::invalid_graph,node.source,"RS context inside child order is invalid");
            const auto& part=plane[size_t(child*stride+column)];
            if(!part.states||part.states>15||part.minimum==infinity)
              return fail(work.err,errc::invalid_graph,node.source,"RS context child message is unavailable");
            uint64_t response{};
            if(!sum_cost(part.minimum,uint64_t(!(part.states&(1u<<state))),response,work.err)||
               !sum_cost(cost,response,cost,work.err))return false;
          }
          inside.cost[state]=cost;
        }
      }
      auto minimum=inside.cost[0];
      for(unsigned state=1;state<4;++state)if(inside.cost[state]<minimum)minimum=inside.cost[state];
      if(minimum==infinity)return fail(work.err,errc::invalid_graph,node.source,"RS context form has no allowed state");
      uint8_t states{};
      for(unsigned state=0;state<4;++state)if(inside.cost[state]==minimum)states|=uint8_t(1u<<state);
      plane[size_t(id*stride+column)]={minimum,states};
      if(id==tree.cut)selected_inside[size_t(column)]=inside;
      if(second_inside&&id==second_cut){
        if(!work.take(4))return false;
        (*second_inside)[size_t(column)]=inside;
        if(!checked_add(*second_rows,1,*second_rows))return fail(work.err,errc::overflow,id,"RS paired context row copy count overflows");
      }
    }
  }
  return work.take(0);
}

bool inside_tile(const rs_fold& mask_owner,const rs_tree& global_classes,const fixed_tree& tree,
    uint64_t first_class,uint64_t count,uint64_t stride,ogi::span<message> plane,
    buffer<cost_row>& selected_inside,meter& work,uint64_t& node_class_cells) noexcept {
  return inside_tile_selected(mask_owner,global_classes,tree,first_class,count,stride,plane,selected_inside,
    nullptr,none,nullptr,work,node_class_cells);
}

bool inside_tile(const rs_fold& mask_owner,const rs_tree& global_classes,const fixed_tree& tree,
    uint64_t first_class,uint64_t count,uint64_t stride,buffer<message>& plane,
    buffer<cost_row>& selected_inside,meter& work,uint64_t& node_class_cells) noexcept {
  return inside_tile_selected(mask_owner,global_classes,tree,first_class,count,stride,
    ogi::span<message>{plane.data(),plane.size()},selected_inside,
    nullptr,none,nullptr,work,node_class_cells);
}

bool inside_pair_tile(const rs_fold& mask_owner,const rs_tree& global_classes,const fixed_tree& tree,uint64_t second_cut,
    uint64_t first_class,uint64_t count,uint64_t stride,buffer<message>& plane,buffer<cost_row>& first_inside,
    buffer<cost_row>& second_inside,meter& work,uint64_t& node_class_cells,uint64_t& second_rows) noexcept {
  return inside_tile_selected(mask_owner,global_classes,tree,first_class,count,stride,
    ogi::span<message>{plane.data(),plane.size()},first_inside,
    &second_inside,second_cut,&second_rows,work,node_class_cells);
}

bool inside_tile_indexed(const rs_fold& mask_owner,const rs_tree& global_classes,const fixed_tree& tree,
    ogi::span<const uint64_t> global_ids,uint64_t first_index,uint64_t count,uint64_t stride,
    buffer<message>& plane,buffer<cost_row>& selected_inside,meter& work,uint64_t& node_class_cells) noexcept {
  return inside_tile_selected(mask_owner,global_classes,tree,first_index,count,stride,
    ogi::span<message>{plane.data(),plane.size()},selected_inside,
    nullptr,none,nullptr,work,node_class_cells,&global_ids);
}

bool inside_dag_tile(const rs_fold& mask_owner,const rs_tree& global_classes,const inside_dag& dag,
    uint64_t first_class,uint64_t count,uint64_t stride,buffer<message>& plane,
    meter& work,uint64_t& node_class_cells) noexcept {
  if(!work.take(0))return false;
  if(!mask_owner.usable()||!global_classes.usable()||dag.nodes.empty()||dag.roots.empty())
    return fail(work.err,errc::invalid_graph,0,"RS inside DAG inputs are unavailable");
  if(&mask_owner.observations()!=&global_classes)
    return fail(work.err,errc::unsupported,0,"RS inside DAG needs the exact observation owner");
  if(first_class>global_classes.class_count()||count>global_classes.class_count()-first_class||count>stride)
    return fail(work.err,errc::invalid_graph,first_class,"RS inside DAG class span is invalid");
  uint64_t cells{};
  if(!checked_mul(dag.nodes.size(),stride,cells)||cells>__SIZE_MAX__)
    return fail(work.err,errc::overflow,0,"RS inside DAG plane span overflows");
  if(plane.size()<cells)return fail(work.err,errc::invalid_graph,0,"RS inside DAG plane is too small");
  for(auto root:dag.roots){
    if(!work.take())return false;
    if(root>=dag.nodes.size())return fail(work.err,errc::invalid_graph,root,"RS inside DAG root is invalid");
  }
  for(size_t id=0;id<dag.nodes.size();++id){
    const auto& node=dag.nodes[id];
    if(node.children_begin>dag.children.size()||node.child_count>dag.children.size()-node.children_begin)
      return fail(work.err,errc::invalid_graph,id,"RS inside DAG child span is invalid");
    if((node.logical_leaf!=none&&node.child_count)||(node.logical_leaf==none&&!node.child_count))
      return fail(work.err,errc::invalid_graph,id,"RS inside DAG form kind is invalid");
    for(uint64_t column=0;column<count;++column){
      if(!work.take())return false;
      if(!checked_add(node_class_cells,1,node_class_cells))
        return fail(work.err,errc::overflow,id,"RS inside DAG cell counter overflows");
      const auto class_id=first_class+column;const auto* cls=global_classes.class_info(class_id);
      if(!cls)return fail(work.err,errc::invalid_graph,class_id,"RS inside DAG class is invalid");
      cost_row inside{};for(unsigned state=0;state<4;++state)inside.cost[state]=infinity;
      if(node.logical_leaf!=none){
        uint8_t allowed{};if(!mask_owner.mask(node.logical_leaf,cls->representative_site,allowed,work.err))return false;
        if(!allowed||allowed>15)return fail(work.err,errc::invalid_graph,id,"RS inside DAG mask is invalid");
        for(unsigned state=0;state<4;++state)if(allowed&(1u<<state))inside.cost[state]=0;
      }else{
        for(unsigned state=0;state<4;++state){
          uint64_t cost{};
          // Every ordered edge contributes, including repeated child IDs.
          for(uint64_t c=0;c<node.child_count;++c){
            if(!work.take())return false;
            const auto child=dag.children[size_t(node.children_begin+c)];
            if(child>=id)return fail(work.err,errc::invalid_graph,id,"RS inside DAG child order is invalid");
            const auto& value=plane[size_t(child*stride+column)];
            if(!value.states||value.states>15||value.minimum==infinity)
              return fail(work.err,errc::invalid_graph,id,"RS inside DAG child message is unavailable");
            uint64_t attached{};
            if(!sum_cost(value.minimum,uint64_t(!(value.states&(1u<<state))),attached,work.err)||
               !sum_cost(cost,attached,cost,work.err))return false;
          }
          inside.cost[state]=cost;
        }
      }
      auto minimum=inside.cost[0];
      for(unsigned state=1;state<4;++state)if(inside.cost[state]<minimum)minimum=inside.cost[state];
      if(minimum==infinity)return fail(work.err,errc::invalid_graph,id,"RS inside DAG has no allowed state");
      uint8_t states{};
      for(unsigned state=0;state<4;++state)if(inside.cost[state]==minimum)states|=uint8_t(1u<<state);
      plane[size_t(id*stride+column)]={minimum,states};
    }
  }
  return work.take(0);
}

static bool inside_boundary_tile_selected(const rs_fold& mask_owner,const rs_tree& global_classes,const fixed_tree& tree,
    const rs_context& original_inside,const rs_context* auxiliary_inside,uint64_t auxiliary_cut,
    inside_profile_tile* profile,uint64_t first_class,uint64_t count,uint64_t stride,
    buffer<message>& plane,buffer<cost_row>& selected_inside,meter& work,uint64_t& node_class_cells,
    uint64_t& reused_classes) noexcept {
  if(!work.take(0))return false;
  if(!mask_owner.usable()||!global_classes.usable()||tree.nodes.empty()||tree.cut>=tree.nodes.size())
    return fail(work.err,errc::invalid_graph,0,"RS inside boundary inputs are unavailable");
  const auto* original=original_inside.carrier_view(work.err);if(!original)return false;
  if(&mask_owner.observations()!=&global_classes||&original->observations()!=&global_classes||
     original_inside.row_count()!=global_classes.class_count())
    return fail(work.err,errc::unsupported,0,"RS inside boundary observation owner differs");
  if(auxiliary_inside){
    if(!work.take())return false;
    const auto* auxiliary=auxiliary_inside->carrier_view(work.err);if(!auxiliary)return false;
    if(&auxiliary->observations()!=&global_classes||auxiliary_inside->row_count()!=global_classes.class_count())
      return fail(work.err,errc::unsupported,0,"RS auxiliary boundary observation owner differs");
    if(!auxiliary_cut||auxiliary_cut>=tree.nodes.size()||auxiliary_cut==tree.cut)
      return fail(work.err,errc::invalid_graph,auxiliary_cut,"RS auxiliary boundary cut is invalid");
  }
  const auto profile_take=[&](uint64_t amount) noexcept {
    const auto before=work.work;const bool taken=work.take(amount);
    if(!checked_add(profile->work,work.work-before,profile->work))
      return fail(work.err,errc::overflow,0,"RS active A profile work overflows");
    return taken;
  };
  if(profile){
    if(!profile_take(1))return false;
    if(bool(profile->capture)==bool(profile->replay)||!profile->cut||profile->cut>=tree.nodes.size()||profile->cut==tree.cut||
       (profile->replay&&auxiliary_inside)||(profile->capture&&auxiliary_inside&&profile->cut==auxiliary_cut)||
       (profile->capture&&profile->capture->size()!=global_classes.class_count())||
       (profile->replay&&profile->replay->size()!=global_classes.class_count()))
      return fail(work.err,errc::invalid_graph,0,"RS active A profile tile binding is invalid");
  }
  if(first_class>global_classes.class_count()||count>global_classes.class_count()-first_class||count>stride)
    return fail(work.err,errc::invalid_graph,first_class,"RS inside boundary class span is invalid");
  uint64_t cells{};
  if(!checked_mul(tree.nodes.size(),stride,cells)||cells>__SIZE_MAX__)
    return fail(work.err,errc::overflow,0,"RS inside boundary plane span overflows");
  if(plane.size()<cells||selected_inside.size()<stride)
    return fail(work.err,errc::invalid_graph,0,"RS inside boundary buffers are too small");
  for(size_t id=tree.nodes.size();id-- >0;){
    const auto& node=tree.nodes[id];const bool primary=id==tree.cut;
    const bool raw_profile=profile&&profile->replay&&id==profile->cut;
    const bool boundary=primary||(auxiliary_inside&&id==auxiliary_cut)||raw_profile;
    if(node.children_begin>tree.children.size()||node.child_count>tree.children.size()-node.children_begin)
      return fail(work.err,errc::invalid_graph,node.source,"RS inside boundary child span is invalid");
    if(boundary?(node.logical_leaf!=none||node.child_count):
        ((node.logical_leaf!=none&&node.child_count)||(node.logical_leaf==none&&!node.child_count)))
      return fail(work.err,errc::invalid_graph,node.source,"RS inside boundary form kind is invalid");
    for(uint64_t column=0;column<count;++column){
      if(!work.take())return false;
      if(!checked_add(node_class_cells,1,node_class_cells))
        return fail(work.err,errc::overflow,node.source,"RS inside boundary cell counter overflows");
      const auto class_id=first_class+column;const auto* cls=global_classes.class_info(class_id);
      if(!cls)return fail(work.err,errc::invalid_graph,class_id,"RS inside boundary class is invalid");
      cost_row inside{};for(unsigned state=0;state<4;++state)inside.cost[state]=infinity;
      if(raw_profile){
        if(!checked_add(profile->work,1,profile->work))return fail(work.err,errc::overflow,class_id,"RS active A profile work overflows");
        const auto& row=(*profile->replay)[size_t(class_id)];
        for(unsigned state=0;state<4;++state){if(!profile_take(1))return false;inside.cost[state]=row.cost[state];}
        if(!checked_add(profile->replayed,1,profile->replayed))return fail(work.err,errc::overflow,class_id,"RS active A replay count overflows");
      }else if(boundary){
        const auto* row=primary?original_inside.row(class_id):auxiliary_inside->row(class_id);
        if(!row||row->class_id!=class_id||row->representative_site!=cls->representative_site||
           row->weight!=cls->weight||row->reference!=cls->reference)
          return fail(work.err,errc::invalid_graph,class_id,"RS inside boundary class layout differs");
        for(unsigned state=0;state<4;++state){if(!work.take())return false;inside.cost[state]=row->identity_inside[state];}
      }else if(node.logical_leaf!=none){
        uint8_t allowed{};if(!mask_owner.mask(node.logical_leaf,cls->representative_site,allowed,work.err))return false;
        if(!allowed||allowed>15)return fail(work.err,errc::invalid_graph,node.source,"RS inside boundary mask is invalid");
        for(unsigned state=0;state<4;++state)if(allowed&(1u<<state))inside.cost[state]=0;
      }else{
        for(unsigned state=0;state<4;++state){
          uint64_t cost{};
          for(uint64_t c=0;c<node.child_count;++c){
            if(!work.take())return false;
            const auto child=tree.children[size_t(node.children_begin+c)];
            if(child<=id||child>=tree.nodes.size())
              return fail(work.err,errc::invalid_graph,node.source,"RS inside boundary child order is invalid");
            const auto& value=plane[size_t(child*stride+column)];
            if(!value.states||value.states>15||value.minimum==infinity)
              return fail(work.err,errc::invalid_graph,node.source,"RS inside boundary child message is unavailable");
            uint64_t attached{};
            if(!sum_cost(value.minimum,uint64_t(!(value.states&(1u<<state))),attached,work.err)||
               !sum_cost(cost,attached,cost,work.err))return false;
          }
          inside.cost[state]=cost;
        }
      }
      auto minimum=inside.cost[0];
      for(unsigned state=1;state<4;++state)if(inside.cost[state]<minimum)minimum=inside.cost[state];
      if(minimum==infinity)return fail(work.err,errc::invalid_graph,node.source,"RS inside boundary has no allowed state");
      uint8_t states{};
      for(unsigned state=0;state<4;++state)if(inside.cost[state]==minimum)states|=uint8_t(1u<<state);
      plane[size_t(id*stride+column)]={minimum,states};
      if(primary)selected_inside[size_t(column)]=inside;
      if(boundary){
        if(!checked_add(reused_classes,1,reused_classes))return fail(work.err,errc::overflow,class_id,"RS inside boundary class counter overflows");
      }
      if(profile&&profile->capture&&id==profile->cut){
        if(!profile_take(4))return false;
        (*profile->capture)[size_t(class_id)]=inside;
        if(!checked_add(profile->captured,1,profile->captured))return fail(work.err,errc::overflow,class_id,"RS active A capture count overflows");
      }
    }
  }
  return work.take(0);
}

bool inside_boundary_tile(const rs_fold& mask_owner,const rs_tree& global_classes,const fixed_tree& tree,
    const rs_context& original_inside,uint64_t first_class,uint64_t count,uint64_t stride,
    buffer<message>& plane,buffer<cost_row>& selected_inside,meter& work,uint64_t& node_class_cells,
    uint64_t& reused_classes) noexcept {
  return inside_boundary_tile_selected(mask_owner,global_classes,tree,original_inside,nullptr,none,nullptr,
    first_class,count,stride,plane,selected_inside,work,node_class_cells,reused_classes);
}

bool inside_two_boundary_tile(const rs_fold& mask_owner,const rs_tree& global_classes,const fixed_tree& tree,
    const rs_context& primary_inside,uint64_t auxiliary_cut,const rs_context& auxiliary_inside,
    uint64_t first_class,uint64_t count,uint64_t stride,buffer<message>& plane,
    buffer<cost_row>& selected_inside,meter& work,uint64_t& node_class_cells,uint64_t& reused_classes) noexcept {
  return inside_boundary_tile_selected(mask_owner,global_classes,tree,primary_inside,&auxiliary_inside,auxiliary_cut,nullptr,
    first_class,count,stride,plane,selected_inside,work,node_class_cells,reused_classes);
}

bool inside_active_profile_tile(const rs_fold& mask_owner,const rs_tree& global_classes,const fixed_tree& tree,
    const rs_context& primary_inside,const rs_context* auxiliary_inside,uint64_t auxiliary_cut,inside_profile_tile& profile,
    uint64_t first_class,uint64_t count,uint64_t stride,buffer<message>& plane,buffer<cost_row>& selected_inside,
    meter& work,uint64_t& node_class_cells,uint64_t& reused_classes) noexcept {
  return inside_boundary_tile_selected(mask_owner,global_classes,tree,primary_inside,auxiliary_inside,auxiliary_cut,&profile,
    first_class,count,stride,plane,selected_inside,work,node_class_cells,reused_classes);
}

} // namespace ogi_phylo::rs_context_detail
