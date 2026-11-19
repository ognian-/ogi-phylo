#include "rs_conditional_compact_internal.hpp"

namespace ogi_phylo::rs_conditional_chart_detail::compact {
namespace {
constexpr uint64_t none=__UINT64_MAX__,infinity=rs_envelope_infinity;
bool add(uint64_t& to,uint64_t amount,error& err) noexcept {
  return checked_add(to,amount,to)||fail(err,errc::overflow,0,"conditional compact counter overflows");
}
template<class T> bool append(buffer<T>& out,const T& value,memory_budget& memory,meter& work) noexcept {
  if(!work.take())return false;
  // All banks are admitted/reserved before their first record. Never hide a
  // growing-bank copy or an uninitialized numeric-cell loop inside append.
  if(out.size()==out.capacity())return fail(work.err,errc::resource_limit,out.size(),"compact reserved bank is exhausted");
  if(!out.push(value,work.err))return false;
  memory.note_copy(sizeof(T));return true;
}
bool two_children(const rs_envelope_detail::query& g,uint64_t id,uint64_t (&children)[2],meter& work) noexcept {
  if(!work.take())return false;
  if(id>=g.nodes.size())return fail(work.err,errc::invalid_graph,id,"compact fixed form is unavailable");
  const auto& n=g.nodes[size_t(id)];
  if(n.logical_leaf!=none||n.partition_count!=1||n.partitions_begin>=g.partitions.size())
    return fail(work.err,errc::invalid_graph,id,"compact fixed form is not binary");
  const auto& p=g.partitions[size_t(n.partitions_begin)];
  if(p.slot_count!=2||p.slots_begin>g.slots.size()||2>g.slots.size()-p.slots_begin)
    return fail(work.err,errc::invalid_graph,id,"compact fixed slots are invalid");
  for(unsigned s=0;s<2;++s){
    if(!work.take())return false;
    const auto& slot=g.slots[size_t(p.slots_begin+s)];
    if(slot.child_count!=1||slot.children_begin>=g.children.size())
      return fail(work.err,errc::invalid_graph,id,"compact fixed child has alternatives");
    children[s]=g.children[size_t(slot.children_begin)];
    if(children[s]>=id)return fail(work.err,errc::invalid_graph,id,"compact fixed child order differs");
  }
  return true;
}
bool extent(uint64_t count,uint64_t size,uint64_t& bytes,error& err) noexcept {
  return (checked_mul(count,size,bytes)&&bytes<=__SIZE_MAX__)||
    fail(err,errc::overflow,count,"conditional compact extent overflows");
}
bool allocation(uint64_t payload,uint64_t& total,error& err) noexcept {
  if(!payload)return true;
  uint64_t charged{};
  return (checked_add(payload,16,charged)&&checked_add(total,charged,total))||
    fail(err,errc::overflow,payload,"conditional compact allocation plan overflows");
}
bool valid_message(const message& value,error& err) noexcept {
  return (value.states&&value.states<=15&&value.minimum!=infinity)||
    fail(err,errc::invalid_graph,0,"conditional compact response is unavailable");
}
}

prepared_query::prepared_query(memory_budget& owner,memory_budget& scratch) noexcept
 :owner_{owner},scratch_{scratch},operations_{owner,true},partitions_{owner,true},ports_{owner,true},
  alternatives_{owner,true},path_regions_{owner,true},instructions_{owner,true},regions_{owner,true},
  records_{owner,true},rows_{owner,true},selectors_{scratch,true},staged_selectors_{scratch,true},expanded_{scratch,true},
  references_{scratch,true},active_{scratch,true},indices_{scratch,true},changed_{scratch,true},pending_{scratch,true},
  plane_{scratch,true},reuse_{owner,scratch}{}

void prepared_query::observe() noexcept {
  progress_.fixed_node_class_cells=responses_.fixed_node_class_cells;
  progress_.basis_node_class_cells=responses_.basis_node_class_cells;
  progress_.encoding_work=responses_.encoding_work;progress_.application_work=responses_.application_work;
  progress_.encodes=responses_.encodes;progress_.applications=responses_.applications;
  progress_.plan_ready=compiled_;progress_.responses_ready=ready_;
  const auto& reuse=reuse_.metrics();
  progress_.reuse_dependency_arcs=reuse.dependency_arcs;progress_.reuse_cached_operations=reuse.cached_operations;
  progress_.reuse_classes=reuse.classes;progress_.reuse_capacity_bytes=reuse.capacity_bytes;progress_.reuse_charge_bytes=reuse.charge_bytes;
  progress_.reuse_dirty_operations=reuse.dirty_operations;progress_.reuse_dirty_arcs=reuse.dirty_arcs;
  progress_.reuse_reads=reuse.reads;progress_.reuse_writes=reuse.writes;progress_.reuse_miss_tiles=reuse.miss_tiles;
  progress_.reuse_committed_tiles=reuse.committed_tiles;progress_.reuse_requested=reuse.requested;
  progress_.reuse_ready=reuse.ready;progress_.reuse_fallback=reuse.fallback;progress_.reuse_withdrawn=reuse.withdrawn;
}
bool prepared_query::copies(uint64_t owner,uint64_t scratch,meter& work) noexcept {
  if(owner_.tracked_copy_bytes()<owner||scratch_.tracked_copy_bytes()<scratch)
    return fail(work.err,errc::overflow,0,"compact copy observation moved backwards");
  return add(progress_.copy_bytes,owner_.tracked_copy_bytes()-owner,work.err)&&
    add(progress_.copy_bytes,scratch_.tracked_copy_bytes()-scratch,work.err);
}

bool prepared_query::fixed_region(uint64_t root,uint64_t& out,meter& work) noexcept {
  if(root<source_->nodes.size()&&source_->nodes[size_t(root)].logical_leaf!=none){
    // Rich DAG compilation gives leaves their own fixed records. Reserving
    // a whole-grammar DFS stack for each singleton would repeat linear
    // allocation/zero-fill traffic for every leaf.
    const auto first=instructions_.size();
    if(!append(instructions_,fixed_instruction{source_->nodes[size_t(root)].logical_leaf,0,0},owner_,work))return false;
    out=regions_.size();
    if(!append(regions_,region{first,1},owner_,work))return false;
    if(!maximum_region_)maximum_region_=1;
    return add(progress_.fixed_nodes,1,work.err);
  }
  struct frame {uint64_t source{},next{},children[2]{},ready[2]{};};
  buffer<frame> stack{scratch_,true};
  const auto first=instructions_.size();
  if(!stack.reserve(source_->nodes.size(),work.err))return false;
  if(!append(stack,frame{root},scratch_,work))return false;
  const auto finish=[&](uint64_t result) noexcept {
    stack.pop();
    if(!stack.empty()){
      if(!work.take())return false;
      auto& parent=stack[stack.size()-1];parent.ready[size_t(parent.next-1)]=result;
      scratch_.note_copy(sizeof(uint64_t));
    }
    return true;
  };
  while(!stack.empty()){
    if(!work.take())return false;
    auto& f=stack[stack.size()-1];
    if(f.source>=source_->nodes.size())return fail(work.err,errc::invalid_graph,f.source,"compact fixed source is unavailable");
    const auto& source=source_->nodes[size_t(f.source)];
    if(source.logical_leaf!=none){
      const auto result=instructions_.size()-first;
      if(!append(instructions_,fixed_instruction{source.logical_leaf,0,0},owner_,work)||!finish(result))return false;
    }else if(!f.next){
      if(!two_children(*source_,f.source,f.children,work))return false;
      f.next=1;scratch_.note_copy(sizeof(f.next));
      const auto child=f.children[0];
      if(!append(stack,frame{child},scratch_,work))return false;
    }else if(f.next==1){
      if(!work.take())return false;
      f.next=2;scratch_.note_copy(sizeof(f.next));const auto child=f.children[1];
      if(!append(stack,frame{child},scratch_,work))return false;
    }else{
      const auto result=instructions_.size()-first;
      if(f.ready[0]>=result||f.ready[1]>=result)
        return fail(work.err,errc::invalid_graph,f.source,"compact fixed program order differs");
      if(!append(instructions_,fixed_instruction{none,f.ready[0],f.ready[1]},owner_,work)||!finish(result))return false;
    }
  }
  const auto count=instructions_.size()-first;
  if(!count)return fail(work.err,errc::invalid_graph,root,"compact fixed region is empty");
  out=regions_.size();
  if(!append(regions_,region{first,count},owner_,work))return false;
  if(count>maximum_region_)maximum_region_=count;
  return add(progress_.fixed_nodes,count,work.err);
}

bool prepared_query::compile(const rs_envelope_detail::query& source,uint64_t root,
    const buffer<uint64_t>& port_nodes,const void* version,const rs_fold& carrier,meter& work) noexcept {
  const auto begin=work.work,owner_copies=owner_.tracked_copy_bytes(),scratch_copies=scratch_.tracked_copy_bytes();progress_.requested=true;
  const bool ok=[&]() noexcept {
    if(compiled_||source_||!version||!carrier.usable()||root>=source.nodes.size()||source.order.size()!=source.nodes.size())
      return fail(work.err,errc::invalid_graph,root,"compact compilation input is invalid");
    source_=&source;carrier_=&carrier;observations_=&carrier.observations();version_=version;
    classes_=observations_->class_count();progress_.classes=classes_;
    struct descriptor {bool dependent{};uint64_t operation{none};};
    buffer<descriptor> descriptions{scratch_,true};buffer<uint64_t> port_map{scratch_,true},chain{scratch_,true};
    if(!descriptions.reserve(source.nodes.size(),work.err)||!port_map.reserve(source.nodes.size(),work.err)||
       !chain.reserve(source.nodes.size(),work.err)||!ports_.reserve(port_nodes.size(),work.err)||
       !operations_.reserve(source.nodes.size(),work.err)||!partitions_.reserve(source.partitions.size(),work.err)||
       !alternatives_.reserve(source.children.size(),work.err)||!path_regions_.reserve(source.nodes.size(),work.err)||
       !instructions_.reserve(source.nodes.size(),work.err)||!regions_.reserve(source.nodes.size(),work.err)||
       !records_.reserve(source.nodes.size(),work.err))return false;
    for(size_t i=0;i<source.nodes.size();++i){
      if(!append(port_map,none,scratch_,work))return false;
    }
    for(size_t p=0;p<port_nodes.size();++p){
      if(!work.take())return false;
      const auto id=port_nodes[p];
      if(id>=port_map.size()||port_map[size_t(id)]!=none)
        return fail(work.err,errc::invalid_graph,p,"compact port roots are invalid");
      port_map[size_t(id)]=p;scratch_.note_copy(sizeof(uint64_t));
      if(!append(ports_,port{none,0,0},owner_,work))return false;
    }
    const auto ensure=[&](uint64_t source_id,uint64_t& result) noexcept {
      if(!work.take())return false;
      if(source_id>=descriptions.size())return fail(work.err,errc::invalid_graph,source_id,"compact dependency is unavailable");
      auto& description=descriptions[size_t(source_id)];
      if(description.operation!=none){result=description.operation;return true;}
      operation op{};op.record=records_.size();
      if(!description.dependent){
        uint64_t r{};if(!fixed_region(source_id,r,work))return false;
        op.type=kind::fixed;
        if(!append(records_,record{kind::fixed,r,1},owner_,work)||!add(progress_.fixed_roots,1,work.err))return false;
      }else{
        chain.clear();uint64_t current=source_id;
        while(descriptions[size_t(current)].operation==none){
          uint64_t children[2]{};if(!two_children(source,current,children,work))return false;
          const bool left=descriptions[size_t(children[0])].dependent,right=descriptions[size_t(children[1])].dependent;
          if(left==right)return fail(work.err,errc::invalid_graph,current,"compact path is not one-boundary binary");
          uint64_t r{};if(!fixed_region(children[left?1:0],r,work)||!append(chain,r,scratch_,work))return false;
          current=children[left?0:1];
        }
        op.type=kind::path;op.left=descriptions[size_t(current)].operation;
        const auto first=path_regions_.size();
        for(size_t i=chain.size();i-- >0;)if(!append(path_regions_,chain[i],owner_,work))return false;
        if(!append(records_,record{kind::path,first,chain.size()},owner_,work)||
           !add(progress_.transfer_paths,1,work.err)||!add(progress_.unary_nodes,chain.size(),work.err))return false;
      }
      result=operations_.size();
      if(!append(operations_,op,owner_,work)||!work.take())return false;
      description.operation=result;scratch_.note_copy(sizeof(uint64_t));return true;
    };
    for(size_t position=0;position<source.order.size();++position){
      if(!work.take())return false;
      const auto id=source.order[position];
      if(id!=position)return fail(work.err,errc::invalid_graph,id,"compact source order is not canonical");
      const auto& n=source.nodes[position];
      if(!append(descriptions,descriptor{},scratch_,work))return false;
      auto& description=descriptions[position];
      const auto p=port_map[position];
      if(!n.pure_choice&&(p!=none||(source.has_pure_choices&&n.logical_leaf==none))){
        description.dependent=true;
        operation op{};op.type=kind::port;op.first=partitions_.size();op.count=n.partition_count;op.left=p;
        if(!n.partition_count||n.partitions_begin>source.partitions.size()||n.partition_count>source.partitions.size()-n.partitions_begin)
          return fail(work.err,errc::invalid_graph,id,"compact port partitions are invalid");
        for(uint64_t q=0;q<n.partition_count;++q){
          if(!work.take())return false;
          const auto& original=source.partitions[size_t(n.partitions_begin+q)];partition part{};
          if(original.slot_count!=2||original.slots_begin>source.slots.size()||2>source.slots.size()-original.slots_begin)
            return fail(work.err,errc::invalid_graph,id,"compact port slots are invalid");
          for(unsigned s=0;s<2;++s){
            if(!work.take())return false;
            const auto& slot=source.slots[size_t(original.slots_begin+s)];
            if(!slot.child_count||slot.children_begin>source.children.size()||slot.child_count>source.children.size()-slot.children_begin)
              return fail(work.err,errc::invalid_graph,id,"compact port alternatives are invalid");
            part.first[s]=alternatives_.size();part.count[s]=slot.child_count;
            for(uint64_t a=0;a<slot.child_count;++a){uint64_t child{};
              if(!ensure(source.children[size_t(slot.children_begin+a)],child)||!append(alternatives_,child,owner_,work))return false;
            }
          }
          if(!append(partitions_,part,owner_,work))return false;
        }
        description.operation=operations_.size();
        if(!append(operations_,op,owner_,work)||!work.take())return false;
        if(p!=none){ports_[size_t(p)]={description.operation,op.first,op.count};owner_.note_copy(sizeof(port));}
      }else if(n.pure_choice){
        if(!source.has_pure_choices||n.logical_leaf!=none||n.partition_count||!n.child_count||
           n.children_begin>source.children.size()||n.child_count>source.children.size()-n.children_begin)
          return fail(work.err,errc::invalid_graph,id,"compact zero-edge choice is invalid");
        operation op{};op.type=kind::choice;op.first=alternatives_.size();op.count=n.child_count;
        for(uint64_t a=0;a<n.child_count;++a){uint64_t child{};
          if(!ensure(source.children[size_t(n.children_begin+a)],child)||!append(alternatives_,child,owner_,work))return false;
        }
        description.dependent=true;description.operation=operations_.size();
        if(!append(operations_,op,owner_,work))return false;
        if(p!=none){ports_[size_t(p)]={description.operation,0,0};owner_.note_copy(sizeof(port));}
      }else if(n.logical_leaf==none){
        uint64_t children[2]{};if(!two_children(source,id,children,work))return false;
        const bool left=descriptions[size_t(children[0])].dependent,right=descriptions[size_t(children[1])].dependent;
        description.dependent=left||right;
        if(left&&right){operation op{};op.type=kind::binary;
          if(!ensure(children[0],op.left)||!ensure(children[1],op.right))return false;
          description.operation=operations_.size();if(!append(operations_,op,owner_,work))return false;
        }
      }
    }
    if(!ensure(root,root_))return false;
    progress_.live_nodes=operations_.size();
    uint64_t arcs=alternatives_.size();
    for(const auto& op:operations_){if(!work.take())return false;
      if(op.type==kind::binary){if(!add(arcs,2,work.err))return false;}
      else if(op.type==kind::path&&!add(arcs,1,work.err))return false;
    }
    progress_.live_arcs=arcs;
    uint64_t geometry{};
    const auto charge_geometry=[&](uint64_t count,uint64_t size) noexcept {uint64_t bytes{};
      return extent(count,size,bytes,work.err)&&allocation(bytes,geometry,work.err);};
    if(!charge_geometry(operations_.capacity(),sizeof(operation))||!charge_geometry(partitions_.capacity(),sizeof(partition))||
       !charge_geometry(ports_.capacity(),sizeof(port))||!charge_geometry(alternatives_.capacity(),sizeof(uint64_t))||
       !charge_geometry(path_regions_.capacity(),sizeof(uint64_t))||!charge_geometry(instructions_.capacity(),sizeof(fixed_instruction))||
       !charge_geometry(regions_.capacity(),sizeof(region))||!charge_geometry(records_.capacity(),sizeof(record)))return false;
    progress_.geometry_capacity_bytes=geometry;
    if(!work.take(0))return false;
    compiled_=true;return true;
  }();
  const bool accounted=add(progress_.compile_work,work.work-begin,work.err);
  const bool copied=copies(owner_copies,scratch_copies,work);observe();return ok&&accounted&&copied;
}

bool prepared_query::append_message(buffer<message>& out,const message& value,meter& work) noexcept {
  return append(out,value,scratch_,work);
}
bool prepared_query::prepare_reuse(meter& work) noexcept {
  buffer<dependency> edges{scratch_,true};buffer<uint64_t> cacheable{scratch_,true};error allocation_error{};
  const auto fallback=[&]() noexcept {return reuse_.initialize(operations_.size(),classes_,width_,{},{},work);};
  uint64_t edge_bytes{};
  if(!extent(progress_.live_arcs,sizeof(dependency),edge_bytes,work.err))return false;
  if(!work.take())return false;
  if(!edges.reserve(size_t(progress_.live_arcs),allocation_error)){
    if(allocation_error.code==errc::resource_limit)return fallback();
    work.err=allocation_error;return false;
  }
  if(!work.take())return false;
  if(!cacheable.reserve(operations_.size(),allocation_error)){
    if(allocation_error.code==errc::resource_limit)return fallback();
    work.err=allocation_error;return false;
  }
  const auto edge=[&](uint64_t input,uint64_t consumer) noexcept {
    if(input>=consumer)return fail(work.err,errc::invalid_graph,input,"compact dependency order is invalid");
    return append(edges,dependency{input,consumer},scratch_,work);
  };
  for(size_t i=0;i<operations_.size();++i){
    if(!work.take())return false;
    const auto& op=operations_[i];
    if(op.type!=kind::fixed&&!append(cacheable,uint64_t(i),scratch_,work))return false;
    if(op.type==kind::binary){if(!edge(op.left,i)||!edge(op.right,i))return false;}
    else if(op.type==kind::path){if(!edge(op.left,i))return false;}
    else if(op.type==kind::choice){
      for(uint64_t a=0;a<op.count;++a)if(!edge(alternatives_[size_t(op.first+a)],i))return false;
    }else if(op.type==kind::port){
      for(uint64_t p=0;p<op.count;++p){
        if(!work.take())return false;
        const auto& part=partitions_[size_t(op.first+p)];
        for(unsigned s=0;s<2;++s)for(uint64_t a=0;a<part.count[s];++a)
          if(!edge(alternatives_[size_t(part.first[s]+a)],i))return false;
      }
    }
  }
  if(!work.take()||edges.size()!=progress_.live_arcs)return work.err.code!=errc::none?false:
    fail(work.err,errc::invalid_graph,edges.size(),"compact dependency arc count differs");
  return reuse_.initialize(operations_.size(),classes_,width_,{edges.data(),edges.size()},{cacheable.data(),cacheable.size()},work);
}
bool prepared_query::queue_reference(uint64_t node,bool increase,meter& work) noexcept {
  if(!work.take()||node>=operations_.size())return work.err.code!=errc::none?false:
    fail(work.err,errc::invalid_graph,node,"compact reference dependency is unavailable");
  return append(pending_,reference_change{node,increase},scratch_,work);
}
bool prepared_query::queue_inputs(uint64_t node,bool increase,meter& work) noexcept {
  if(!work.take()||node>=operations_.size())return work.err.code!=errc::none?false:
    fail(work.err,errc::invalid_graph,node,"compact reference operation is unavailable");
  const auto& op=operations_[size_t(node)];
  if(op.type==kind::binary)return queue_reference(op.left,increase,work)&&queue_reference(op.right,increase,work);
  if(op.type==kind::path)return queue_reference(op.left,increase,work);
  if(op.type==kind::choice){
    for(uint64_t a=0;a<op.count;++a)if(!queue_reference(alternatives_[size_t(op.first+a)],increase,work))return false;
    return true;
  }
  if(op.type==kind::port){
    const selected relaxed{};
    const auto& selection=op.left==none?relaxed:selectors_[size_t(op.left)];
    const auto first=selection.fixed?selection.partition:0,parts=selection.fixed?1:op.count;
    for(uint64_t p=0;p<parts;++p){
      if(!work.take())return false;
      const auto& part=partitions_[size_t(op.first+first+p)];
      for(unsigned s=0;s<2;++s){
        const auto offset=selection.fixed?(s?selection.right:selection.left):0;
        const auto alternatives=selection.fixed?1:part.count[s];
        for(uint64_t a=0;a<alternatives;++a)
          if(!queue_reference(alternatives_[size_t(part.first[s]+offset+a)],increase,work))return false;
      }
    }
  }
  return true;
}
bool prepared_query::drain_references(meter& work) noexcept {
  while(!pending_.empty()){
    if(!work.take())return false;
    const auto change=pending_[pending_.size()-1];pending_.pop();
    if(!work.take(2))return false;
    auto& references=references_[size_t(change.node)];auto& expanded=expanded_[size_t(change.node)];
    if(change.increase){
      if(references==none)return fail(work.err,errc::overflow,change.node,"compact incoming references overflow");
      ++references;scratch_.note_copy(sizeof(uint64_t));
      if(references==1){
        if(!work.take())return false;
        expanded=1;scratch_.note_copy(sizeof(uint8_t));
        if(!queue_inputs(change.node,true,work))return false;
      }
    }else{
      if(!references)return fail(work.err,errc::invalid_graph,change.node,"compact incoming references underflow");
      --references;scratch_.note_copy(sizeof(uint64_t));
      if(!references){
        if(!work.take())return false;
        indices_[size_t(change.node)]=none;scratch_.note_copy(sizeof(uint64_t));
        if(expanded){
          if(!work.take())return false;
          expanded=0;scratch_.note_copy(sizeof(uint8_t));
          if(!queue_inputs(change.node,false,work))return false;
        }
      }
    }
  }
  return true;
}
bool prepared_query::region_value(uint64_t id,uint64_t site,buffer<message>& values,message& out,meter& work) noexcept {
  if(id>=regions_.size())return fail(work.err,errc::invalid_graph,id,"compact fixed region is unavailable");
  const auto& region=regions_[size_t(id)];values.clear();
  for(uint64_t i=0;i<region.count;++i){
    const auto& instruction=instructions_[size_t(region.first+i)];message result{};
    if(instruction.leaf!=none){
      if(!leaf(*carrier_,instruction.leaf,site,result,work,responses_.fixed_node_class_cells))return false;
    }else{
      if(instruction.left>=values.size()||instruction.right>=values.size())
        return fail(work.err,errc::invalid_graph,i,"compact fixed row order differs");
      if(!binary(values[size_t(instruction.left)],values[size_t(instruction.right)],result,work,responses_.fixed_node_class_cells))return false;
    }
    if(!append_message(values,result,work))return false;
  }
  if(values.empty())return fail(work.err,errc::invalid_graph,id,"compact fixed row is empty");
  out=values[values.size()-1];return true;
}

bool prepared_query::prepare(uint64_t width,meter& work) noexcept {
  const auto begin=work.work,owner_copies=owner_.tracked_copy_bytes(),scratch_copies=scratch_.tracked_copy_bytes();
  const bool ok=[&]() noexcept {
    if(!compiled_||ready_||!width||!classes_||!records_.size())
      return fail(work.err,errc::invalid_graph,0,"compact preparation state is invalid");
    uint64_t count{},bytes{},plane_cells{},plane_bytes{},preparation{},runtime{},events{},event_bytes{};
    if(!checked_mul(classes_,records_.size(),count)||!extent(count,sizeof(transfer),bytes,work.err)||
       !checked_mul(operations_.size(),width,plane_cells)||!extent(plane_cells,sizeof(message),plane_bytes,work.err))
      return fail(work.err,errc::overflow,0,"compact response banks overflow");
    uint64_t region_bytes{};if(!extent(maximum_region_,sizeof(message),region_bytes,work.err)||
       !allocation(region_bytes,preparation,work.err)||!allocation(plane_bytes,runtime,work.err)||
       !allocation(uint64_t(operations_.size())*sizeof(uint8_t),runtime,work.err))return false;
    uint64_t indices_bytes{};if(!extent(operations_.size(),sizeof(uint64_t),indices_bytes,work.err))return false;
    for(unsigned i=0;i<3;++i)if(!allocation(indices_bytes,runtime,work.err))return false;
    if(!checked_add(progress_.live_arcs,1,events)||!extent(events,sizeof(reference_change),event_bytes,work.err)||
       !allocation(event_bytes,runtime,work.err))return false;
    uint64_t selector_bytes{};
    if(!extent(ports_.size(),sizeof(selected),selector_bytes,work.err)||!allocation(selector_bytes,runtime,work.err))return false;
    if(!allocation(selector_bytes,runtime,work.err)||!extent(ports_.size(),sizeof(uint64_t),selector_bytes,work.err)||
       !allocation(selector_bytes,runtime,work.err))return false;
    // The scalar baseline is optional and attempts its own allocation after
    // these mandatory banks. Refusing it must retain complete compact passes.
    const auto scratch_needed=preparation>runtime?preparation:runtime;
    uint64_t cache_charge{};if(!allocation(bytes,cache_charge,work.err))return false;
    if(owner_.current()>owner_.limit()||cache_charge>owner_.limit()-owner_.current()||
       scratch_.current()>scratch_.limit()||scratch_needed>scratch_.limit()-scratch_.current())
      return fail(work.err,errc::resource_limit,bytes,"compact prepared banks exceed retained roles");
    progress_.cache_payload_bytes=bytes;const auto owner_before=owner_.current();
    if(!rows_.reserve(size_t(count),work.err))return false;
    progress_.cache_capacity_bytes=uint64_t(rows_.capacity())*sizeof(transfer);
    progress_.cache_charge_bytes=owner_.current()-owner_before;
    {
      const auto scratch_before=scratch_.current();buffer<message> values{scratch_,true};
      if(!values.reserve(size_t(maximum_region_),work.err))return false;
      progress_.preparation_scratch_peak_bytes=scratch_.current()-scratch_before;
      for(uint64_t c=0;c<classes_;++c){
        if(!work.take())return false;
        const auto* cls=observations_->class_info(c);
        if(!cls||!cls->weight||cls->reference>3)return fail(work.err,errc::invalid_graph,c,"compact global class is invalid");
        for(size_t r=0;r<records_.size();++r){
          if(!work.take())return false;
          const auto& rec=records_[r];transfer stored{};
          if(rec.type==kind::fixed){message value{};
            if(!region_value(rec.first,cls->representative_site,values,value,work))return false;
            stored={value.minimum,value.states};
          }else{
            message carries[4]{};
            for(unsigned state=0;state<4;++state){if(!work.take())return false;carries[state]={0,uint8_t(1u<<state)};}
            for(uint64_t step=0;step<rec.count;++step){
              if(!work.take())return false;
              message fixed{};
              if(!region_value(path_regions_[size_t(rec.first+step)],cls->representative_site,values,fixed,work))return false;
              for(unsigned state=0;state<4;++state)
                if(!binary(carries[state],fixed,carries[state],work,responses_.basis_node_class_cells))return false;
            }
            if(!encode(carries,stored,work,responses_))return false;
          }
          uint64_t expected{};
          if(!checked_mul(c,records_.size(),expected)||!checked_add(expected,r,expected)||rows_.size()!=expected||rows_.capacity()<count)
            return fail(work.err,errc::invalid_graph,c,"compact response capture order differs");
          if(!append(rows_,stored,owner_,work))return false;
        }
      }
    }
    if(rows_.size()!=count)return fail(work.err,errc::invalid_graph,rows_.size(),"compact response capture is incomplete");
    if(!plane_.reserve(size_t(plane_cells),work.err)||!selectors_.reserve(ports_.size(),work.err)||
       !staged_selectors_.reserve(ports_.size(),work.err)||!expanded_.reserve(operations_.size(),work.err)||
       !references_.reserve(operations_.size(),work.err)||!indices_.reserve(operations_.size(),work.err)||
       !active_.reserve(operations_.size(),work.err)||!changed_.reserve(ports_.size(),work.err)||!pending_.reserve(size_t(events),work.err))return false;
    for(size_t i=0;i<operations_.size();++i)
      if(!append(expanded_,uint8_t{0},scratch_,work)||!append(references_,uint64_t{0},scratch_,work)||!append(indices_,none,scratch_,work))return false;
    for(size_t p=0;p<ports_.size();++p)if(!append(selectors_,selected{},scratch_,work))return false;
    progress_.live_plane_capacity_bytes=uint64_t(plane_.capacity())*sizeof(message);width_=width;
    if(!prepare_reuse(work))return false;
    if(!work.take(0))return false;
    ready_=true;source_=nullptr;return true;
  }();
  const bool accounted=add(progress_.prepare_work,work.work-begin,work.err);
  const bool copied=copies(owner_copies,scratch_copies,work);observe();return ok&&accounted&&copied;
}

bool prepared_query::select_prefix(const rs_conditional_chart_choice* choices,size_t count,meter& work) noexcept {
  const auto begin=work.work,owner_copies=owner_.tracked_copy_bytes(),scratch_copies=scratch_.tracked_copy_bytes();selected_=tile_ready_=false;
  const bool ok=[&]() noexcept {
    if(!ready_||(count&&!choices)||count>ports_.size())return fail(work.err,errc::invalid_graph,count,"compact prefix is unavailable");
    staged_selectors_.clear();changed_.clear();
    for(size_t p=0;p<ports_.size();++p)if(!append(staged_selectors_,selected{},scratch_,work))return false;
    for(size_t i=0;i<count;++i){
      if(!work.take())return false;
      const auto& c=choices[i];
      if(c.port>=ports_.size()||staged_selectors_[size_t(c.port)].fixed||c.partition>=ports_[size_t(c.port)].count)
        return fail(work.err,errc::invalid_graph,i,"compact selector coordinate differs");
      const auto& part=partitions_[size_t(ports_[size_t(c.port)].first+c.partition)];
      if(c.left>=part.count[0]||c.right>=part.count[1])return fail(work.err,errc::invalid_graph,i,"compact context selector differs");
      staged_selectors_[size_t(c.port)]={c.partition,c.left,c.right,true};scratch_.note_copy(sizeof(selected));
    }
    for(size_t p=0;p<ports_.size();++p){
      if(!work.take())return false;
      const auto& old=selectors_[p];const auto& next=staged_selectors_[p];
      if(old.fixed!=next.fixed||old.partition!=next.partition||old.left!=next.left||old.right!=next.right)
        if(!append(changed_,ports_[p].node,scratch_,work))return false;
    }
    if(!reuse_.invalidate({changed_.data(),changed_.size()},work))return false;
    // Disconnect all changed live ports with the OLD map. Expanded flags
    // prevent duplicate releases when a changed ancestor also disconnects a
    // changed descendant. Shared inputs keep their other reached users.
    for(const auto node:changed_){
      if(!work.take())return false;
      if(references_[size_t(node)]&&expanded_[size_t(node)]){
        if(!work.take())return false;
        expanded_[size_t(node)]=0;scratch_.note_copy(sizeof(uint8_t));
        if(!queue_inputs(node,false,work)||!drain_references(work))return false;
      }
    }
    for(const auto node:changed_){
      if(!work.take())return false;
      const auto p=operations_[size_t(node)].left;
      selectors_[size_t(p)]=staged_selectors_[size_t(p)];scratch_.note_copy(sizeof(selected));
    }
    if(!selection_initialized_){
      if(!queue_reference(root_,true,work)||!drain_references(work))return false;
      selection_initialized_=true;
    }
    // Reconnect with the COMPLETE NEW map. A newly reached nested port is
    // expanded immediately; its later changed-port visit cannot add twice.
    for(const auto node:changed_){
      if(!work.take())return false;
      if(references_[size_t(node)]&&!expanded_[size_t(node)]){
        if(!work.take())return false;
        expanded_[size_t(node)]=1;scratch_.note_copy(sizeof(uint8_t));
        if(!queue_inputs(node,true,work)||!drain_references(work))return false;
      }
    }
    active_.clear();
    for(size_t i=0;i<operations_.size();++i){if(!work.take())return false;
      if(references_[i]){indices_[i]=active_.size();scratch_.note_copy(sizeof(uint64_t));if(!append(active_,uint64_t(i),scratch_,work))return false;}
    }
    if(!work.take(0))return false;
    selected_=true;return true;
  }();
  const bool accounted=add(progress_.selection_work,work.work-begin,work.err);
  const bool copied=copies(owner_copies,scratch_copies,work);
  // Cursor rollback cannot repair partially transitioned reference counts.
  // Withdraw this prepared geometry before any possible direct retry.
  if(!ok||!accounted||!copied){ready_=false;selected_=false;reuse_.withdraw();}
  observe();return ok&&accounted&&copied;
}

bool prepared_query::port_value(const operation& op,uint64_t column,uint64_t stride,uint64_t current,
    message& out,meter& work) noexcept {
  const selected relaxed{};
  const auto& selection=op.left==none?relaxed:selectors_[size_t(op.left)];
  const auto first=selection.fixed?selection.partition:0,parts=selection.fixed?1:op.count;
  uint64_t inside[4]{infinity,infinity,infinity,infinity};
  for(uint64_t p=0;p<parts;++p){
    const auto& part=partitions_[size_t(op.first+first+p)];
    for(unsigned state=0;state<4;++state){uint64_t cost{};
      for(unsigned s=0;s<2;++s){uint64_t best=infinity;
        const auto offset=selection.fixed?(s?selection.right:selection.left):0;
        const auto count=selection.fixed?1:part.count[s];
        for(uint64_t a=0;a<count;++a){
          if(!work.take())return false;
          const auto child=alternatives_[size_t(part.first[s]+offset+a)];
          if(child>=indices_.size()||indices_[size_t(child)]>=current)
            return fail(work.err,errc::invalid_graph,child,"compact port input is not ready");
          const auto& value=plane_[size_t(indices_[size_t(child)]*stride+column)];uint64_t candidate{};
          if(!valid_message(value,work.err))return false;
          if(!checked_add(value.minimum,uint64_t(!(value.states&(1u<<state))),candidate)||candidate==infinity)
            return fail(work.err,errc::overflow,child,"compact port edge cost overflows");
          if(candidate<best)best=candidate;
        }
        if(best==infinity||!checked_add(cost,best,cost)||cost==infinity)
          return fail(work.err,errc::overflow,0,"compact port cost overflows");
      }
      if(cost<inside[state])inside[state]=cost;
    }
  }
  auto minimum=inside[0];for(unsigned s=1;s<4;++s)if(inside[s]<minimum)minimum=inside[s];
  if(minimum==infinity)return fail(work.err,errc::invalid_graph,0,"compact port has no state");
  uint8_t states{};for(unsigned s=0;s<4;++s)if(inside[s]==minimum)states|=uint8_t(1u<<s);
  out={minimum,states};return true;
}

bool prepared_query::evaluate_tile(const void* version,const rs_fold& carrier,uint64_t first,uint64_t count,
    uint64_t width,meter& work,uint64_t& node_class_cells) noexcept {
  const auto begin=work.work,before_cells=progress_.live_node_class_cells;
  const auto owner_copies=owner_.tracked_copy_bytes(),scratch_copies=scratch_.tracked_copy_bytes();
  tile_ready_=false;
  const bool ok=[&]() noexcept {
    if(!ready_||!selected_||version!=version_||&carrier!=carrier_||&carrier.observations()!=observations_||
       carrier.observations().class_count()!=classes_||!count||width!=width_||count>width||first>classes_||count>classes_-first)
      return fail(work.err,errc::invalid_graph,first,"compact numerical binding differs");
    plane_.clear();
    for(size_t i=0;i<active_.size();++i){
      const auto& op=operations_[size_t(active_[i])];
      const message* cached{};
      if(!reuse_.lookup(active_[i],first,count,cached,work))return false;
      for(uint64_t c=0;c<width;++c){message result{};
        // Tail padding is explicitly initialized and metered, never reduced.
        if(c>=count){if(!append_message(plane_,result,work))return false;continue;}
        if(cached){if(!reuse_.read(cached,c,result,work)||!valid_message(result,work.err))return false;}
        else if(op.type==kind::binary){
          if(indices_[size_t(op.left)]>=i||indices_[size_t(op.right)]>=i)
            return fail(work.err,errc::invalid_graph,i,"compact binary input is not ready");
          if(!binary(plane_[size_t(indices_[size_t(op.left)]*width+c)],plane_[size_t(indices_[size_t(op.right)]*width+c)],
              result,work,progress_.live_node_class_cells))return false;
        }else{
          if(!work.take()||!add(progress_.live_node_class_cells,1,work.err))return false;
          if(op.type==kind::choice){
            result={infinity,0};
            for(uint64_t a=0;a<op.count;++a){
              if(!work.take())return false;
              const auto child=alternatives_[size_t(op.first+a)];
              if(child>=indices_.size()||indices_[size_t(child)]>=i)
                return fail(work.err,errc::invalid_graph,child,"compact choice input is not ready");
              const auto& value=plane_[size_t(indices_[size_t(child)]*width+c)];
              if(!valid_message(value,work.err))return false;
              if(value.minimum<result.minimum)result=value;
              else if(value.minimum==result.minimum)result.states|=value.states;
            }
            if(!valid_message(result,work.err))return false;
          }else if(op.type==kind::port){if(!port_value(op,c,width,i,result,work))return false;}
          else{
            uint64_t row{};
            if(!checked_mul(first+c,records_.size(),row)||!checked_add(row,op.record,row)||row>=rows_.size())
              return fail(work.err,errc::invalid_graph,row,"compact cached response is unavailable");
            if(op.type==kind::fixed){
              if(!work.take()||!add(progress_.response_reads,1,work.err))return false;
              const auto& cached=rows_[size_t(row)];
              if(!cached.offsets||cached.offsets>15)return fail(work.err,errc::invalid_graph,row,"compact fixed mask is invalid");
              result={cached.minimum,uint8_t(cached.offsets)};if(!valid_message(result,work.err))return false;
            }else{
              if(indices_[size_t(op.left)]>=i)return fail(work.err,errc::invalid_graph,i,"compact path input is not ready");
              const auto before=work.work;
              const bool applied=apply(rows_[size_t(row)],plane_[size_t(indices_[size_t(op.left)]*width+c)],result,work,responses_);
              if(work.work>before&&!add(progress_.response_reads,1,work.err))return false;
              if(!applied)return false;
            }
          }
        }
        if(!cached&&op.type!=kind::fixed&&!reuse_.stage(active_[i],first,c,result,work))return false;
        if(!append_message(plane_,result,work))return false;
      }
    }
    if(!work.take(0)||!reuse_.commit({active_.data(),active_.size()},first,count,work))return false;
    tile_ready_=true;return true;
  }();
  // Actual completed/started live-cell prefixes survive failures as well.
  const bool accounted=add(progress_.evaluation_work,work.work-begin,work.err);
  const bool counted=add(node_class_cells,progress_.live_node_class_cells-before_cells,work.err);
  const bool copied=copies(owner_copies,scratch_copies,work);observe();
  if(!ok||!accounted||!counted||!copied){ready_=false;selected_=tile_ready_=false;reuse_.withdraw();observe();}
  return ok&&accounted&&counted&&copied;
}

const message* prepared_query::root_response(uint64_t column) const noexcept {
  if(!ready_||!selected_||!tile_ready_||column>=width_||root_>=indices_.size())return nullptr;
  const auto index=indices_[size_t(root_)];
  if(index==none||index>=active_.size())return nullptr;
  const auto offset=index*width_+column;
  return offset<plane_.size()?&plane_[size_t(offset)]:nullptr;
}
} // namespace ogi_phylo::rs_conditional_chart_detail::compact
