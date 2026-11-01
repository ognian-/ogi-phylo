#include "rs_scaffold_internal.hpp"
#include "rs_fold_internal.hpp"
#include "rs_envelope_internal.hpp"
#include "rs_materialize_internal.hpp"

namespace ogi_phylo {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
using rs_envelope_detail::meter;
using rs_envelope_detail::query;
using rs_scaffold_detail::domain;
bool add(uint64_t& target,uint64_t value,error& err) noexcept {
  return checked_add(target,value,target)||fail(err,errc::overflow,0,"RS scaffold counter overflows");
}
bool children(const rs_fold& source,uint64_t id,uint64_t (&out)[2],meter& work) noexcept {
  if(!work.take())return false;
  const auto* node=source.node(id);
  if(!node||node->logical_leaf!=none||node->partition_count!=1)
    return fail(work.err,errc::unsupported,id,"RS scaffold needs fixed binary forms");
  const auto* part=source.partition(node->partitions_begin);
  if(!part||part->slot_count!=2)return fail(work.err,errc::unsupported,id,"RS scaffold form is not binary");
  for(unsigned s=0;s<2;++s){
    if(!work.take())return false;
    const auto* slot=source.slot(part->slots_begin+s);
    if(!slot||slot->alternative_count!=1)return fail(work.err,errc::unsupported,id,"RS scaffold child has choices");
    out[s]=source.alternative(slot->alternatives_begin);
    if(out[s]>=id||!source.node(out[s]))return fail(work.err,errc::invalid_graph,id,"RS scaffold child order is invalid");
  }
  return true;
}
bool copied(memory_budget& memory,uint64_t bytes,rs_scaffold_metrics& report,error& err) noexcept {
  if(!add(report.source_copy_bytes,bytes,err))return false;
  memory.note_copy(bytes);return true;
}
struct compiled {
  query grammar;
  buffer<uint64_t> option_roots,port_nodes,port_map;
  uint64_t root{none};
  explicit compiled(memory_budget& memory) noexcept
    :grammar{memory},option_roots{memory,true},port_nodes{memory,true},port_map{memory,true}{}
};
bool append_node(query& grammar,uint64_t leaf,const uint64_t* children,size_t count,
    uint64_t& out,meter& work,rs_scaffold_metrics& report) noexcept {
  if(!work.take())return false;
  rs_envelope_detail::node node{};node.logical_leaf=leaf;node.partitions_begin=grammar.partitions.size();
  node.children_begin=grammar.children.size();node.child_count=count;
  if(leaf==none){
    if(count!=2)return fail(work.err,errc::invalid_graph,0,"RS scaffold compiled form is not binary");
    const auto slots=grammar.slots.size();
    for(size_t s=0;s<count;++s){
      if(!work.take())return false;
      if(children[s]>=grammar.nodes.size())return fail(work.err,errc::invalid_graph,s,"RS scaffold compiled child is unavailable");
      const auto begin=grammar.children.size();
      if(!grammar.children.push(children[s],work.err)||!grammar.slots.push({begin,1},work.err)||
         !copied(grammar.memory,sizeof(uint64_t)+sizeof(rs_envelope_detail::slot),report,work.err))return false;
    }
    if(!grammar.partitions.push({slots,count},work.err)||
       !copied(grammar.memory,sizeof(rs_fold_partition),report,work.err))return false;
    node.partition_count=1;
  }else if(count)return fail(work.err,errc::invalid_graph,leaf,"RS scaffold terminal has children");
  out=grammar.nodes.size();
  return grammar.nodes.push(node,work.err)&&grammar.order.push(out,work.err)&&
    copied(grammar.memory,sizeof(node)+sizeof(uint64_t),report,work.err);
}
// Compile fixed option trees first, ports second, and their fixed scaffold last.
// No Cartesian display enumeration is needed. Forest copies and their actual
// class-tile work remain explicit; no unmeasured universal memo is introduced.
bool compile_tree(const rs_fold& source,uint64_t root,bool scaffold,compiled& data,meter& work,
    rs_scaffold_metrics& report,uint64_t& out) noexcept {
  struct frame {uint64_t node{},source_children[2]{},ready_children[2]{},next{};bool initialized{};};
  buffer<frame> stack{data.grammar.memory,true};
  if(!stack.push({root},work.err)||!copied(data.grammar.memory,sizeof(frame),report,work.err))return false;
  const auto finish=[&](uint64_t id) noexcept {
    stack.pop();
    if(stack.empty())out=id;
    else stack[stack.size()-1].ready_children[stack[stack.size()-1].next-1]=id;
  };
  while(!stack.empty()){
    if(!work.take())return false;
    auto& current=stack[stack.size()-1];
    if(!current.initialized){
      if(scaffold){
        if(current.node>=data.port_map.size())return fail(work.err,errc::invalid_graph,current.node,"RS scaffold source form is invalid");
        const auto port=data.port_map[size_t(current.node)];
        if(port!=none){finish(data.port_nodes[size_t(port)]);continue;}
      }
      const auto* node=source.node(current.node);
      if(!node)return fail(work.err,errc::invalid_graph,current.node,"RS scaffold fixed option is unavailable");
      if(node->logical_leaf!=none){
        uint64_t id{};if(!append_node(data.grammar,node->logical_leaf,nullptr,0,id,work,report))return false;
        finish(id);continue;
      }
      if(!children(source,current.node,current.source_children,work))return false;
      current.initialized=true;
    }
    if(current.next<2){
      const auto child=current.source_children[current.next++];
      if(!stack.push({child},work.err)||!copied(data.grammar.memory,sizeof(frame),report,work.err))return false;
    }else{
      uint64_t id{};
      if(!append_node(data.grammar,none,current.ready_children,2,id,work,report))return false;
      finish(id);
    }
  }
  return work.take(0);
}
bool compile_domain(const rs_fold& carrier,const domain& bound,compiled& data,meter& work,
    rs_scaffold_metrics& report) noexcept {
  auto& grammar=data.grammar;
  if(!data.option_roots.resize(bound.options.size(),work.err)||!data.port_nodes.resize(bound.ports.size(),work.err)||
     !data.port_map.resize(size_t(carrier.node_count()),work.err))return false;
  for(auto& entry:data.port_map){if(!work.take())return false;entry=none;}
  for(size_t i=0;i<bound.options.size();++i){
    const auto option=bound.options[i];
    if(!compile_tree(*option.source,option.node,false,data,work,report,data.option_roots[i]))return false;
  }
  for(size_t i=0;i<bound.ports.size();++i){
    if(!work.take())return false;
    const auto& port=bound.ports[i];rs_envelope_detail::node node{};
    node.partitions_begin=grammar.partitions.size();node.partition_count=port.partition_count;
    node.children_begin=grammar.children.size();
    for(uint64_t p=0;p<port.partition_count;++p){
      if(!work.take())return false;
      const auto& partition=bound.partitions[size_t(port.partition_begin+p)];const auto slots=grammar.slots.size();
      for(unsigned s=0;s<2;++s){
        const auto begin=grammar.children.size();
        for(uint64_t a=0;a<partition.count[s];++a){
          if(!work.take()||!grammar.children.push(data.option_roots[size_t(partition.begin[s]+a)],work.err)||
             !copied(grammar.memory,sizeof(uint64_t),report,work.err))return false;
        }
        if(!grammar.slots.push({begin,partition.count[s]},work.err)||
           !copied(grammar.memory,sizeof(rs_envelope_detail::slot),report,work.err))return false;
      }
      if(!grammar.partitions.push({slots,2},work.err)||
         !copied(grammar.memory,sizeof(rs_fold_partition),report,work.err))return false;
    }
    node.child_count=grammar.children.size()-node.children_begin;
    data.port_nodes[i]=grammar.nodes.size();data.port_map[size_t(port.requested.cut)]=i;
    if(!grammar.nodes.push(node,work.err)||!grammar.order.push(data.port_nodes[i],work.err)||
       !copied(grammar.memory,sizeof(node)+sizeof(uint64_t),report,work.err))return false;
  }
  if(!compile_tree(carrier,carrier.root(),true,data,work,report,data.root))return false;
  grammar.nodes[size_t(data.root)].output_root=true;
  if(!grammar.seeds.push(data.root,work.err)||!copied(grammar.memory,sizeof(uint64_t),report,work.err))return false;
  // Every dependency precedes its consumer. Prove that the one real scaffold
  // root reaches every compiled option/port before the generic numerical pass.
  buffer<uint8_t> reachable{grammar.memory,true};
  if(!reachable.resize(grammar.nodes.size(),work.err))return false;
  reachable[size_t(data.root)]=1;uint64_t output_roots{};
  for(size_t id=grammar.nodes.size();id-- >0;){
    if(!work.take())return false;
    const auto& node=grammar.nodes[id];output_roots+=uint64_t(node.output_root);
    if(node.logical_leaf!=none){
      if(node.partition_count||node.child_count||node.logical_leaf>=carrier.observations().leaf_count())
        return fail(work.err,errc::invalid_graph,id,"RS scaffold compiled terminal is invalid");
    }else if(!node.partition_count||node.partitions_begin>grammar.partitions.size()||
             node.partition_count>grammar.partitions.size()-node.partitions_begin)
      return fail(work.err,errc::invalid_graph,id,"RS scaffold compiled partitions are invalid");
    if(node.children_begin>grammar.children.size()||node.child_count>grammar.children.size()-node.children_begin)
      return fail(work.err,errc::invalid_graph,id,"RS scaffold compiled child extent is invalid");
    for(uint64_t c=0;c<node.child_count;++c){
      if(!work.take())return false;
      const auto child=grammar.children[size_t(node.children_begin+c)];
      if(child>=id)return fail(work.err,errc::invalid_graph,id,"RS scaffold compiled dependency order is invalid");
      if(reachable[id])reachable[size_t(child)]=1;
    }
    for(uint64_t p=0;p<node.partition_count;++p){
      const auto& partition=grammar.partitions[size_t(node.partitions_begin+p)];
      if(partition.slot_count!=2||partition.slots_begin>grammar.slots.size()||partition.slot_count>grammar.slots.size()-partition.slots_begin)
        return fail(work.err,errc::invalid_graph,id,"RS scaffold compiled slot extent is invalid");
      for(unsigned s=0;s<2;++s){
        if(!work.take())return false;
        const auto& slot=grammar.slots[size_t(partition.slots_begin+s)];
        if(!slot.child_count||slot.children_begin<node.children_begin||slot.children_begin>grammar.children.size()||
           slot.child_count>grammar.children.size()-slot.children_begin||
           slot.children_begin+slot.child_count>node.children_begin+node.child_count)
          return fail(work.err,errc::invalid_graph,id,"RS scaffold compiled alternatives are invalid");
      }
    }
  }
  if(output_roots!=1||grammar.order.size()!=grammar.nodes.size())
    return fail(work.err,errc::invalid_graph,0,"RS scaffold must have one complete output root");
  for(const auto reached:reachable){
    if(!work.take())return false;
    if(!reached)return fail(work.err,errc::invalid_graph,0,"RS scaffold compilation contains an unreachable form");
  }
  report.compiled_nodes=grammar.nodes.size();report.compiled_partitions=grammar.partitions.size();
  report.compiled_slots=grammar.slots.size();report.compiled_alternatives=grammar.children.size();
  return work.take(0);
}
bool snapshot(const rs_fold& carrier,const domain& bound,const compiled& data,bool identity,
    rs_materialize_detail::tree& selected,meter& work,rs_scaffold_metrics& report) noexcept {
  struct input {const rs_fold* source{};uint64_t node{};bool scaffold{};};
  buffer<input> pending{data.grammar.memory,true};buffer<uint64_t> replacements{data.grammar.memory,true};
  if(!replacements.resize(bound.ports.size(),work.err)||!pending.push({&carrier,carrier.root(),true},work.err)||
     !copied(data.grammar.memory,sizeof(input),report,work.err))return false;
  for(size_t id=0;id<pending.size();++id){
    if(!work.take())return false;
    const auto current=pending[id];const auto* original=current.source->node(current.node);
    if(!original)return fail(work.err,errc::invalid_graph,current.node,"RS scaffold selected source is unavailable");
    const auto port=current.scaffold?data.port_map[size_t(current.node)]:none;
    uint64_t fixed_children[2]{};uint64_t count{};
    if(port!=none){++replacements[size_t(port)];count=2;}
    else if(original->logical_leaf==none){if(!children(*current.source,current.node,fixed_children,work))return false;count=2;}
    rs_materialize_detail::node emitted{};emitted.logical_leaf=original->logical_leaf;
    emitted.children_begin=selected.children.size();emitted.child_count=count;
    for(uint64_t s=0;s<count;++s){
      if(!work.take())return false;
      input child{};
      if(port!=none){
        const auto& selected_port=bound.ports[size_t(port)];
        const auto p=identity?0:selected_port.requested.partition;
        const auto choice=identity?0:(s?selected_port.requested.right:selected_port.requested.left);
        const auto& row=bound.partitions[size_t(selected_port.partition_begin+p)];
        const auto option=bound.options[size_t(row.begin[s]+choice)];child={option.source,option.node,false};
      }else child={current.source,fixed_children[s],current.scaffold};
      if(pending.size()>=carrier.node_count())return fail(work.err,errc::invalid_graph,id,"RS scaffold selected tree exceeds the carrier");
      const auto next=pending.size();
      if(!pending.push(child,work.err)||!selected.children.push(next,work.err)||
         !copied(data.grammar.memory,sizeof(input)+sizeof(uint64_t),report,work.err))return false;
    }
    if(!selected.nodes.push(emitted,work.err)||!copied(data.grammar.memory,sizeof(emitted),report,work.err))return false;
  }
  if(selected.nodes.size()!=carrier.node_count())return fail(work.err,errc::invalid_graph,0,"RS scaffold selected tree changed node count");
  for(const auto count:replacements){
    if(!work.take())return false;
    if(count!=1)return fail(work.err,errc::invalid_graph,0,"RS scaffold must replace every port exactly once");
  }
  return work.take(0);
}
bool fix_requested(const domain& bound,compiled& data,meter& work) noexcept {
  for(size_t i=0;i<bound.ports.size();++i){
    if(!work.take())return false;
    const auto& request=bound.ports[i].requested;auto& node=data.grammar.nodes[size_t(data.port_nodes[i])];
    node.partitions_begin+=request.partition;node.partition_count=1;
    const auto& partition=data.grammar.partitions[size_t(node.partitions_begin)];
    for(unsigned s=0;s<2;++s){
      if(!work.take())return false;
      auto& slot=data.grammar.slots[size_t(partition.slots_begin+s)];slot.children_begin+=s?request.right:request.left;slot.child_count=1;
    }
  }
  return work.take(0);
}
} // namespace

rs_scaffold_outcome rs_part_family::scaffold_bounds(const rs_fold& carrier,const rs_fold* const* sources,size_t source_count,
    const rs_scaffold_part* parts,size_t part_count,rs_fold& destination,const load_options& output,
    memory_budget& memory,memory_budget& query_memory,rs_part_family_limits limits,rs_scaffold_metrics& report,
    error& err,rs_scaffold_trace* trace) noexcept {
  report={};report.part_count=part_count;report.source_count=source_count;
  if(destination.attempted_){report.status=rs_status::invalid;
    fail(err,errc::invalid_graph,0,"RS scaffold output initialized twice");return rs_scaffold_outcome::unavailable;}
  destination.attempted_=true;
  if(!carrier.fixed_storage()){report.status=rs_status::unsupported;
    fail(err,errc::unsupported,0,"RS scaffold needs one ready fixed carrier");return rs_scaffold_outcome::unavailable;}
  report.classes=carrier.observations().class_count();report.sites=carrier.observations().site_count();
  report.logical_leaves=carrier.observations().leaf_count();
  const auto failure=[&]() noexcept {
    report.status=err.code==errc::resource_limit?rs_status::incomplete:
      err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
    report.completed=false;
    if(!report.domain_complete){report.count_available=false;report.derivations=0;}
    if(err.code==errc::resource_limit&&report.witness_verified&&destination.usable()){
      report.stop_error=err;err={};report.outcome=rs_scaffold_outcome::retained_incomplete;
      report.equal_bounds=report.lower_bound_available&&report.lower_bound==report.upper_bound;
    }else{
      rs_fold::release_backing(destination.storage_);destination.storage_=nullptr;
      report.outcome=rs_scaffold_outcome::unavailable;
      report.witness_verified=report.requested_complete=report.returned_identity=report.equal_bounds=false;
      report.upper_bound=report.lower_bound=report.fixed_total=0;report.lower_bound_available=report.fixed_complete=false;
      report.verification={};
    }
    return report.outcome;
  };
  if(!output.memory||&memory==&query_memory||output.memory==&memory||output.memory==&query_memory||
     output.memory==carrier.storage_->memory_||output.memory==carrier.storage_->observation_owner_->memory_||
     (trace&&(!trace->memory||trace->memory==&memory||trace->memory==&query_memory||trace->memory==output.memory))){
    fail(err,errc::invalid_graph,0,"RS scaffold needs distinct domain/query/output/trace budgets");return failure();
  }
  for(size_t s=0;s<source_count;++s)if(sources&&sources[s]&&sources[s]->usable())
    if(output.memory==sources[s]->storage_->memory_||output.memory==sources[s]->storage_->observation_owner_->memory_){
      fail(err,errc::invalid_graph,s,"RS scaffold output aliases a donor backing");return failure();
    }
  if(trace)trace->reset();
  const auto trace_baseline=trace?trace->memory->current():0;
  const rs_part_family_limits ceiling{};
  if(limits.max_sources>ceiling.max_sources)limits.max_sources=ceiling.max_sources;
  if(limits.max_options>ceiling.max_options)limits.max_options=ceiling.max_options;
  if(limits.max_derivations>ceiling.max_derivations)limits.max_derivations=ceiling.max_derivations;
  rs_envelope_limits numerical{.work=limits.kernel.work,.max_classes=limits.kernel.max_classes,.tile_classes=limits.kernel.tile_classes,
    .cancellation=limits.kernel.cancellation,.retain_rows=false};
  meter work{numerical,report.work,report.cancelled,err};
  const auto refresh_trace=[&]() noexcept {
    if(!trace)return;
    // Both live payloads were checked by buffer allocation and together fit
    // this distinct budget, so this diagnostic sum cannot overflow its limit.
    trace->capacity_bytes=uint64_t(trace->parts.capacity())*sizeof(rs_scaffold_part_metrics)+
      uint64_t(trace->partitions.capacity())*sizeof(rs_scaffold_partition_metrics);
    trace->charge_bytes=trace->memory->current()-trace_baseline;
    report.trace_copy_bytes=trace->copy_bytes;report.trace_capacity_bytes=trace->capacity_bytes;report.trace_charge_bytes=trace->charge_bytes;
  };
  const bool complete=[&]() noexcept {
    if(!work.take())return false;
    report.control_work=1;
    if(!numerical.tile_classes)
      return fail(err,errc::invalid_graph,0,"RS scaffold class tile width must be positive");
    if(!report.classes||report.classes>numerical.max_classes)
      return fail(err,errc::resource_limit,report.classes,"RS scaffold complete class domain exceeds its limit");
    if(output.root_boundary.storage||output.root_boundary.genome.id||output.root_boundary.genome.count)
      return fail(err,errc::unsupported,0,"RS scaffold retains the original fixed-reference UA");
    domain bound{memory};
    const auto binding_begin=report.work;
    const bool bound_ready=bind_scaffold(carrier,sources,source_count,parts,part_count,memory,query_memory,limits,bound,report,err,trace);
    report.binding_work=report.work-binding_begin;
    if(!bound_ready)return false;
    compiled data{query_memory};const auto compile_begin=report.work;
    const bool compiled_ready=compile_domain(carrier,bound,data,work,report);
    report.compile_work=report.work-compile_begin;
    if(!compiled_ready)return false;
    uint64_t trace_return_copy{},trace_selected_copy{};
    if(trace){
      uint64_t pbytes{},rbytes{};
      if(!checked_mul(trace->parts.capacity(),sizeof(rs_scaffold_part_metrics),pbytes)||
         !checked_mul(trace->partitions.capacity(),sizeof(rs_scaffold_partition_metrics),rbytes)||
         !checked_add(pbytes,rbytes,trace->capacity_bytes)||
         !checked_mul(trace->parts.size(),3*sizeof(uint64_t),trace_return_copy)||
         !checked_add(trace->copy_bytes,trace_return_copy,trace_selected_copy))
        return fail(err,errc::overflow,0,"RS scaffold trace extent overflows");
      trace->completed=true;
    }
    // Prepay final handoff/retirement controls before any useful checkpoint can
    // exhaust its allowance. Cleanup and identity fallback themselves cannot fail.
    uint64_t controls{};
    if(!checked_add(part_count,2,controls))return fail(err,errc::overflow,0,"RS scaffold retirement controls overflow");
    const auto control_begin=report.work;const bool admitted=work.take(controls);
    report.control_work+=report.work-control_begin;
    if(!admitted)return false;
    const auto seed_begin=report.work;rs_joint_metrics seed_emission{};rs_fold seed{};
    const bool seeded=[&]() noexcept {
      rs_materialize_detail::tree identity{query_memory};
      if(!snapshot(carrier,bound,data,true,identity,work,report)||
         !seed.emit_fixed_tree(carrier,identity,output,query_memory,work,seed_emission,rs_normalization::explicit_binary,err))return false;
      const bool verified=seed.score({numerical.work.max_work-report.work},report.seed_verification,err,&query_memory);
      if(!add(report.work,report.seed_verification.work,err)||!add(report.verification_work,report.seed_verification.work,err))return false;
      return verified;
    }();
    report.seed_work=report.work-seed_begin;
    if(!add(report.materialized_nodes,seed_emission.materialized_nodes,err)||
       !add(report.materialized_clade_members,seed_emission.materialized_clade_members,err)||
       !add(report.topology_copy_bytes,seed_emission.topology_copy_bytes,err)||!seeded)return false;
    destination.storage_=seed.storage_;seed.storage_=nullptr;
    report.verification=report.seed_verification;report.upper_bound=report.verification.score;
    report.witness_verified=report.returned_identity=true;report.requested_complete=report.requested_identity;
    if(!work.take(0))return false;
    const auto width=report.classes<numerical.tile_classes?report.classes:numerical.tile_classes;uint64_t cells{};
    if(!checked_mul(data.grammar.nodes.size(),width,cells)||cells>__SIZE_MAX__||width>__SIZE_MAX__)
      return fail(err,errc::overflow,0,"RS scaffold class-tile extent overflows");
    buffer<rs_envelope_detail::message> plane{query_memory,true};buffer<rs_envelope_detail::cost_row> inside{query_memory,true};
    report.max_tile_classes=width;
    const auto pass=[&](bool fixed,uint64_t& total) noexcept {
      if(!work.take()||!plane.resize(size_t(cells),err)||!inside.resize(size_t(width),err))return false;
      uint64_t sum{};
      for(uint64_t first=0;first<report.classes;){
        if(!work.take())return false;
        auto& tiles=fixed?report.fixed_tiles:report.envelope_tiles;
        auto& completed_classes=fixed?report.fixed_classes_completed:report.envelope_classes_completed;
        auto& node_cells=fixed?report.fixed_node_class_cells:report.envelope_node_class_cells;
        ++tiles;const auto count=report.classes-first<width?report.classes-first:width;
        if(!carrier.envelope_tile(carrier.observations(),data.grammar,first,count,width,plane,inside,work,node_cells))return false;
        for(uint64_t c=0;c<count;++c){
          if(!work.take())return false;
          const auto* cls=carrier.observations().class_info(first+c);const auto message=plane[size_t(data.root*width+c)];
          if(!cls||cls->reference>3||!cls->weight||!message.states||message.states>15||message.minimum==rs_envelope_infinity)
            return fail(err,errc::invalid_graph,first+c,"RS scaffold class/root response is invalid");
          uint64_t closed{},weighted{};
          if(!checked_add(message.minimum,uint64_t(!(message.states&(1u<<cls->reference))),closed)||
             !checked_mul(closed,cls->weight,weighted)||!checked_add(sum,weighted,sum))
            return fail(err,errc::overflow,first+c,"RS scaffold weighted bound overflows");
          ++completed_classes;
        }
        first+=count;
      }
      if(!work.take(0))return false;
      total=sum;return true;
    };
    const auto envelope_begin=report.work;uint64_t lower{};const bool relaxed=pass(false,lower);
    report.envelope_work=report.work-envelope_begin;
    if(!relaxed)return false;
    report.lower_bound=lower;report.lower_bound_available=true;
    if(lower>report.upper_bound)return fail(err,errc::invalid_graph,0,"RS scaffold relaxation exceeds its identity witness");
    const auto fixed_begin=report.work;uint64_t fixed_total{};
    const bool fixed=fix_requested(bound,data,work)&&pass(true,fixed_total);
    report.fixed_work=report.work-fixed_begin;
    if(!fixed)return false;
    report.fixed_total=fixed_total;report.fixed_complete=true;
    if(report.requested_identity){
      if(fixed_total!=report.upper_bound)return fail(err,errc::invalid_graph,0,"RS scaffold identity rows disagree with whole verification");
    }else{
      const auto selected_begin=report.work;rs_joint_metrics selected_emission{};rs_fold selected{};
      const bool selected_ready=[&]() noexcept {
        rs_materialize_detail::tree chosen{query_memory};
        if(!snapshot(carrier,bound,data,false,chosen,work,report)||
           !selected.emit_fixed_tree(carrier,chosen,output,query_memory,work,selected_emission,rs_normalization::explicit_binary,err))return false;
        const bool verified=selected.score({numerical.work.max_work-report.work},report.selected_verification,err,&query_memory);
        if(!add(report.work,report.selected_verification.work,err)||!add(report.verification_work,report.selected_verification.work,err)||!verified||!work.take(0))return false;
        if(report.selected_verification.score!=fixed_total||lower>report.selected_verification.score)
          return fail(err,errc::invalid_graph,0,"RS scaffold selected rows disagree with whole verification");
        return true;
      }();
      report.selected_work=report.work-selected_begin;
      if(!add(report.materialized_nodes,selected_emission.materialized_nodes,err)||
         !add(report.materialized_clade_members,selected_emission.materialized_clade_members,err)||
         !add(report.topology_copy_bytes,selected_emission.topology_copy_bytes,err)||!selected_ready)return false;
      if(trace){
        for(auto& row:trace->parts){row.returned_partition=row.requested.partition;row.returned_left=row.requested.left;row.returned_right=row.requested.right;}
        trace->copy_bytes=trace_selected_copy;trace->memory->note_copy(trace_return_copy);
      }
      auto* retired=destination.storage_;destination.storage_=selected.storage_;selected.storage_=nullptr;rs_fold::release_backing(retired);
      report.verification=report.selected_verification;report.upper_bound=report.verification.score;
      report.returned_identity=false;report.requested_complete=true;
    }
    report.equal_bounds=report.lower_bound==report.upper_bound;
    return true;
  }();
  refresh_trace();
  if(!complete)return failure();
  report.status=rs_status::complete;report.outcome=rs_scaffold_outcome::complete;report.completed=true;
  return report.outcome;
}
} // namespace ogi_phylo
