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
  uint64_t root{none},fixed_order_end{};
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
  data.fixed_order_end=grammar.order.size();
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

rs_scaffold_outcome rs_part_family::scaffold_selected(const rs_fold& carrier,const rs_fold* const* sources,size_t source_count,
    const rs_scaffold_part* parts,size_t part_count,rs_fold& destination,const load_options& output,
    memory_budget& memory,memory_budget& query_memory,rs_part_family_limits limits,rs_scaffold_metrics& report,
    error& err,rs_scaffold_trace* trace,rs_scaffold_optimize_metrics* optimization,rs_scaffold_search_mode mode) noexcept {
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
  if(optimization){
    // This admission is outside the unchanged initial bounds packet, but
    // consumes the same caller allowance before that operation begins.
    meter admission{numerical,optimization->setup_work,optimization->cancelled,err};
    if(!admission.take())return failure();
    if(mode!=rs_scaffold_search_mode::exhaustive&&mode!=rs_scaffold_search_mode::prefix_bnb){
      fail(err,errc::unsupported,0,"RS scaffold search mode is unavailable");return failure();
    }
    if(part_count&&!parts){fail(err,errc::invalid_graph,0,"RS scaffold optimizer input span is unavailable");return failure();}
    for(size_t p=0;p<part_count;++p){
      if(!admission.take())return failure();
      if(parts[p].partition||parts[p].left||parts[p].right){
        fail(err,errc::unsupported,p,"RS scaffold optimizer input selectors must be zero");return failure();
      }
    }
    limits.kernel.work.max_work-=optimization->setup_work;
    numerical.work.max_work-=optimization->setup_work;
  }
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
      if(!snapshot(carrier,bound,data,true,identity,work,report))return false;
      if(optimization)++optimization->seed_emission_attempts;
      if(!seed.emit_fixed_tree(carrier,identity,output,query_memory,work,seed_emission,rs_normalization::explicit_binary,err))return false;
      if(optimization){++optimization->seed_emissions_completed;++optimization->seed_score_attempts;}
      const bool verified=seed.score({numerical.work.max_work-report.work},report.seed_verification,err,&query_memory);
      if(optimization&&report.seed_verification.completed)++optimization->seed_scores_completed;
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
    const auto pass=[&](bool fixed,uint64_t& total,meter& pass_work,rs_scaffold_metrics& accounting) noexcept {
      if(!pass_work.take()||!plane.resize(size_t(cells),err)||!inside.resize(size_t(width),err))return false;
      uint64_t sum{};
      for(uint64_t first=0;first<report.classes;){
        if(!pass_work.take())return false;
        auto& tiles=fixed?accounting.fixed_tiles:accounting.envelope_tiles;
        auto& completed_classes=fixed?accounting.fixed_classes_completed:accounting.envelope_classes_completed;
        auto& node_cells=fixed?accounting.fixed_node_class_cells:accounting.envelope_node_class_cells;
        ++tiles;const auto count=report.classes-first<width?report.classes-first:width;
        if(!carrier.envelope_tile(carrier.observations(),data.grammar,first,count,width,plane,inside,pass_work,node_cells))return false;
        for(uint64_t c=0;c<count;++c){
          if(!pass_work.take())return false;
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
      if(!pass_work.take(0))return false;
      total=sum;return true;
    };
    const auto envelope_begin=report.work;uint64_t lower{};const bool relaxed=pass(false,lower,work,report);
    report.envelope_work=report.work-envelope_begin;
    if(!relaxed)return false;
    report.lower_bound=lower;report.lower_bound_available=true;
    if(lower>report.upper_bound)return fail(err,errc::invalid_graph,0,"RS scaffold relaxation exceeds its identity witness");
    const auto fixed_begin=report.work;uint64_t fixed_total{};
    const bool fixed=fix_requested(bound,data,work)&&pass(true,fixed_total,work,report);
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
    if(optimization){
      // Freeze the genuine initial operation while its private domain/query
      // remain live. Extra search must never rewrite this packet or rebind it
      // to an adopted carrier.
      refresh_trace();
      report.status=rs_status::complete;report.outcome=rs_scaffold_outcome::complete;report.completed=true;
      auto& result=*optimization;const auto admission_work=result.setup_work;
      rs_scaffold_metrics extra{};uint64_t extra_work{};
      result.verification=report.verification;result.upper_bound=report.upper_bound;
      extra.source_copy_bytes=sizeof(rs_score_metrics);query_memory.note_copy(sizeof(rs_score_metrics));
      result.lower_bound=report.lower_bound;result.lower_bound_available=report.lower_bound_available;
      result.witness_verified=result.returned_identity=true;
      result.visited_derivations=1;result.selected_derivation=0;result.selected_derivation_available=true;
      auto remaining=numerical;remaining.work.max_work-=report.work;
      meter search_work{remaining,extra_work,result.cancelled,err};
      const auto refresh=[&]() noexcept {
        uint64_t initial_and_admission{};
        if(!checked_add(report.work,admission_work,initial_and_admission)||
           !checked_add(initial_and_admission,extra_work,result.work)||
           !checked_add(report.verification_work,extra.verification_work,result.verification_work)||
           !checked_add(report.materialized_nodes,extra.materialized_nodes,result.materialized_nodes)||
           !checked_add(report.materialized_clade_members,extra.materialized_clade_members,result.materialized_clade_members)||
           !checked_add(report.topology_copy_bytes,extra.topology_copy_bytes,result.topology_copy_bytes)||
           !checked_add(report.source_copy_bytes,extra.source_copy_bytes,result.source_copy_bytes))
          return fail(err,errc::overflow,0,"RS scaffold optimizer totals overflow");
        result.fixed_tiles=extra.fixed_tiles;result.fixed_classes_completed=extra.fixed_classes_completed;
        result.fixed_node_class_cells=extra.fixed_node_class_cells;
        if(trace&&mode==rs_scaffold_search_mode::prefix_bnb){
          uint64_t prefix_bytes{};
          if(!checked_mul(trace->prefixes.capacity(),sizeof(rs_scaffold_prefix_metrics),prefix_bytes)||
             !checked_add(report.trace_capacity_bytes,prefix_bytes,trace->capacity_bytes))
            return fail(err,errc::overflow,0,"RS scaffold prefix trace capacity overflows");
          trace->charge_bytes=trace->memory->current()-trace_baseline;
          result.prefix_trace_rows=trace->prefixes.size();
        }
        result.trace_copy_bytes=trace?trace->copy_bytes:report.trace_copy_bytes;
        result.trace_capacity_bytes=trace?trace->capacity_bytes:report.trace_capacity_bytes;
        result.trace_charge_bytes=trace?trace->charge_bytes:report.trace_charge_bytes;
        return true;
      };
      const auto failed=[&]() noexcept {
        const bool refreshed=refresh();
        result.completed=result.optimal=false;
        if(refreshed&&err.code==errc::resource_limit&&result.witness_verified&&destination.usable()){
          result.status=rs_status::incomplete;result.outcome=rs_scaffold_outcome::retained_incomplete;
          result.stop=result.cancelled?rs_scaffold_optimize_stop::cancelled:rs_scaffold_optimize_stop::resource_limit;
          result.stop_error=err;err={};
        }else{
          result.status=err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
          result.outcome=rs_scaffold_outcome::unavailable;result.stop=rs_scaffold_optimize_stop::invalid;
          result.stop_error=err;
          rs_fold::release_backing(destination.storage_);destination.storage_=nullptr;
          result.verification={};result.upper_bound=result.lower_bound=0;result.lower_bound_available=false;
          result.witness_verified=result.returned_identity=result.selected_derivation_available=false;
          result.selected_derivation=none;result.improved=false;
        }
      };
      const auto finish=[&](rs_scaffold_optimize_stop stop) noexcept {
        if(!refresh()){failed();return;}
        result.status=rs_status::complete;result.outcome=rs_scaffold_outcome::complete;
        result.stop=stop;result.completed=result.optimal=true;
        result.lower_bound=result.upper_bound;result.lower_bound_available=true;
        if(stop==rs_scaffold_optimize_stop::root_bound)result.root_pruned_count_available=false;
        if(stop==rs_scaffold_optimize_stop::root_bound&&report.count_available&&result.visited_count_available&&
           result.prefix_pruned_count_available){
          uint64_t covered{};
          if(!checked_add(result.visited_derivations,result.prefix_pruned_derivations,covered)||covered>report.derivations){
            fail(err,errc::invalid_graph,0,"RS scaffold prefix coverage exceeds the domain");failed();return;
          }
          result.root_pruned_derivations=report.derivations-covered;
          result.root_pruned_count_available=true;
        }
        if(stop==rs_scaffold_optimize_stop::exhausted&&mode==rs_scaffold_search_mode::prefix_bnb&&
           report.count_available&&result.visited_count_available&&result.prefix_pruned_count_available){
          uint64_t covered{};
          if(!checked_add(result.visited_derivations,result.prefix_pruned_derivations,covered)||covered!=report.derivations){
            fail(err,errc::invalid_graph,0,"RS scaffold prefix exhaustion coverage differs from the domain");failed();return;
          }
        }
        if(stop==rs_scaffold_optimize_stop::exhausted&&mode==rs_scaffold_search_mode::prefix_bnb)
          result.root_pruned_count_available=true; // no root-covered descendants
      };
      if(report.equal_bounds){finish(rs_scaffold_optimize_stop::root_bound);return true;}

      // All initial selectors were zero: fix_requested narrowed counts, but
      // left these original BEGIN offsets unchanged. Capture them only when
      // search is necessary; later tuples use absolute origins, never +=.
      struct slot_origin {uint64_t children_begin[2]{};};
      buffer<uint64_t> port_origins{query_memory,true};buffer<slot_origin> partition_origins{query_memory,true};
      const auto setup_begin=extra_work;
      const bool setup=[&]() noexcept {
        for(size_t i=0;i<bound.ports.size();++i){
          if(!search_work.take())return false;
          const auto& port=bound.ports[i];const auto& node=data.grammar.nodes[size_t(data.port_nodes[i])];
          if(!port_origins.push(node.partitions_begin,err)||!copied(query_memory,sizeof(uint64_t),extra,err))return false;
          for(uint64_t p=0;p<port.partition_count;++p){
            if(!search_work.take())return false;
            const auto& partition=data.grammar.partitions[size_t(node.partitions_begin+p)];slot_origin origin{};
            for(unsigned s=0;s<2;++s){
              if(!search_work.take())return false;
              origin.children_begin[s]=data.grammar.slots[size_t(partition.slots_begin+s)].children_begin;
            }
            if(!partition_origins.push(origin,err)||!copied(query_memory,sizeof(origin),extra,err))return false;
          }
        }
        return search_work.take(0);
      }();
      result.setup_work+=extra_work-setup_begin;
      if(!setup){failed();return true;}
      uint64_t ordinal{};bool ordinal_available=true;
      const auto advance=[&](bool& more) noexcept {
        more=false;
        for(size_t i=bound.ports.size();i-- >0;){
          if(!search_work.take())return false;
          auto& port=bound.ports[i];auto& current=port.requested;
          const auto& partition=bound.partitions[size_t(port.partition_begin+current.partition)];
          if(++current.right<partition.count[1]){more=true;break;}current.right=0;
          if(++current.left<partition.count[0]){more=true;break;}current.left=0;
          if(++current.partition<port.partition_count){more=true;break;}current.partition=0;
        }
        if(more&&ordinal_available){
          uint64_t next{};
          if(checked_add(ordinal,1,next))ordinal=next;
          else{ordinal_available=false;ordinal=none;}
        }
        return search_work.take(0);
      };
      const auto select=[&]() noexcept {
        for(size_t i=0;i<bound.ports.size();++i){
          if(!search_work.take())return false;
          const auto& port=bound.ports[i];const auto& request=port.requested;
          auto& node=data.grammar.nodes[size_t(data.port_nodes[i])];
          node.partitions_begin=port_origins[i]+request.partition;node.partition_count=1;
          const auto& partition=data.grammar.partitions[size_t(node.partitions_begin)];
          const auto& origin=partition_origins[size_t(port.partition_begin+request.partition)];
          for(unsigned s=0;s<2;++s){
            if(!search_work.take())return false;
            auto& slot=data.grammar.slots[size_t(partition.slots_begin+s)];
            slot.children_begin=origin.children_begin[s]+(s?request.right:request.left);slot.child_count=1;
          }
        }
        return search_work.take(0);
      };
      struct suffix_count {uint64_t value{};bool available{true};};
      struct prefix_frame {uint64_t row{none};bool identity{};};
      buffer<suffix_count> suffixes{query_memory,true};buffer<prefix_frame> frames{query_memory,true};
      buffer<rs_envelope_detail::message> profiles{query_memory,true};
      size_t prefix_depth=1;bool prefix_advance{};
      const auto copy_profile=[&](rs_envelope_detail::message& to,const rs_envelope_detail::message& from) noexcept {
        uint64_t source_bytes{},profile_bytes{};
        if(!checked_add(extra.source_copy_bytes,sizeof(from),source_bytes)||
           !checked_add(result.profile_copy_bytes,sizeof(from),profile_bytes))
          return fail(err,errc::overflow,0,"RS scaffold profile copies overflow");
        to=from;extra.source_copy_bytes=source_bytes;result.profile_copy_bytes=profile_bytes;
        query_memory.note_copy(sizeof(from));return true;
      };
      // The compiled fixed-option forest precedes every mutable port/scaffold
      // node. Reuse the same cell recurrence and its original attached message;
      // ordinary parent joins still supply exactly one edge.
      const auto range_tile=[&](uint64_t begin,uint64_t end,uint64_t first,uint64_t count,uint64_t& node_cells) noexcept {
        for(uint64_t position=begin;position<end;++position){
          const auto id=data.grammar.order[size_t(position)];
          for(uint64_t c=0;c<count;++c){
            if(!search_work.take()||!add(node_cells,1,err))return false;
            rs_envelope_detail::cost_row row{};
            if(!carrier.envelope_inside_row(carrier.observations(),data.grammar,id,first+c,c,width,plane,row,search_work))return false;
            auto minimum=row.cost[0];for(unsigned s=1;s<4;++s)if(row.cost[s]<minimum)minimum=row.cost[s];
            if(minimum==rs_envelope_infinity)return fail(err,errc::invalid_graph,id,"RS scaffold profile form has no state");
            uint8_t states{};for(unsigned s=0;s<4;++s)if(row.cost[s]==minimum)states|=uint8_t(1u<<s);
            plane[size_t(id*width+c)]={minimum,states};
          }
        }
        return search_work.take(0);
      };
      if(mode==rs_scaffold_search_mode::prefix_bnb){
        const auto metadata_begin=extra_work;
        const bool metadata=[&]() noexcept {
          if(!search_work.take())return false;
          if(bound.ports.size()==__SIZE_MAX__)
            return fail(err,errc::overflow,0,"RS scaffold suffix extent overflows");
          if(!suffixes.resize(bound.ports.size()+1,err)||!frames.resize(bound.ports.size(),err))return false;
          suffixes[bound.ports.size()]={1,true};
          if(!copied(query_memory,sizeof(suffix_count),extra,err))return false;
          for(size_t i=bound.ports.size();i-- >0;){
            if(!search_work.take())return false;
            suffix_count value{};
            value.available=suffixes[i+1].available&&checked_mul(bound.ports[i].derivations,suffixes[i+1].value,value.value);
            if(!value.available)value.value=0;
            suffixes[i]=value;if(!copied(query_memory,sizeof(value),extra,err))return false;
          }
          return search_work.take(0);
        }();
        result.setup_work+=extra_work-metadata_begin;
        if(!metadata){failed();return true;}
        const auto profile_begin=extra_work;
        const bool prepared=[&]() noexcept {
          if(!search_work.take())return false;
          result.profile_options=data.option_roots.size();uint64_t rows{},bytes{};
          if(!checked_mul(result.profile_options,report.classes,rows)||rows>__SIZE_MAX__||
             !checked_mul(rows,sizeof(rs_envelope_detail::message),bytes))
            return fail(err,errc::overflow,0,"RS scaffold profile extent overflows");
          result.profile_rows=rows;const auto baseline=query_memory.current();
          const bool allocated=profiles.resize(size_t(rows),err);
          result.profile_capacity_bytes=uint64_t(profiles.capacity())*sizeof(rs_envelope_detail::message);
          result.profile_charge_bytes=query_memory.current()-baseline;
          if(!allocated)return false;
          result.profile_payload_bytes=bytes;
          for(uint64_t first=0;first<report.classes;){
            if(!search_work.take())return false;
            ++result.profile_tiles;const auto count=report.classes-first<width?report.classes-first:width;
            if(!range_tile(0,data.fixed_order_end,first,count,result.profile_node_class_cells))return false;
            for(size_t option=0;option<data.option_roots.size();++option){
              const auto root=data.option_roots[option];
              for(uint64_t c=0;c<count;++c){
                if(!search_work.take()||!copy_profile(profiles[size_t(uint64_t(option)*report.classes+first+c)],plane[size_t(root*width+c)]))return false;
                ++result.profile_messages_written;
              }
            }
            result.profile_classes_completed+=count;first+=count;
          }
          return search_work.take(0);
        }();
        result.profile_work=extra_work-profile_begin;
        if(!prepared){failed();return true;}
        result.profile_ready=true;
      }
      const auto select_prefix=[&](size_t depth) noexcept {
        for(size_t i=0;i<bound.ports.size();++i){
          if(!search_work.take())return false;
          const auto& port=bound.ports[i];const auto& request=port.requested;
          auto& node=data.grammar.nodes[size_t(data.port_nodes[i])];
          if(i<depth){
            node.partitions_begin=port_origins[i]+request.partition;node.partition_count=1;
            const auto& partition=data.grammar.partitions[size_t(node.partitions_begin)];
            const auto& origin=partition_origins[size_t(port.partition_begin+request.partition)];
            for(unsigned s=0;s<2;++s){
              if(!search_work.take())return false;
              auto& slot=data.grammar.slots[size_t(partition.slots_begin+s)];
              slot.children_begin=origin.children_begin[s]+(s?request.right:request.left);slot.child_count=1;
            }
          }else{
            node.partitions_begin=port_origins[i];node.partition_count=port.partition_count;
            for(uint64_t p=0;p<port.partition_count;++p){
              if(!search_work.take())return false;
              const auto& partition=data.grammar.partitions[size_t(node.partitions_begin+p)];
              const auto& origin=partition_origins[size_t(port.partition_begin+p)];
              const auto& original=bound.partitions[size_t(port.partition_begin+p)];
              for(unsigned s=0;s<2;++s){
                if(!search_work.take())return false;
                auto& slot=data.grammar.slots[size_t(partition.slots_begin+s)];
                slot.children_begin=origin.children_begin[s];slot.child_count=original.count[s];
              }
            }
          }
        }
        return search_work.take(0);
      };
      const auto cached_pass=[&](bool leaf,uint64_t& total) noexcept {
        if(!search_work.take())return false;
        uint64_t sum{};
        for(uint64_t first=0;first<report.classes;){
          if(!search_work.take())return false;
          auto& tiles=leaf?extra.fixed_tiles:result.bound_tiles;
          auto& completed_classes=leaf?extra.fixed_classes_completed:result.bound_classes_completed;
          auto& node_cells=leaf?extra.fixed_node_class_cells:result.bound_node_class_cells;
          ++tiles;const auto count=report.classes-first<width?report.classes-first:width;
          for(size_t option=0;option<data.option_roots.size();++option){
            const auto root=data.option_roots[option];
            for(uint64_t c=0;c<count;++c){
              if(!search_work.take()||!copy_profile(plane[size_t(root*width+c)],profiles[size_t(uint64_t(option)*report.classes+first+c)]))return false;
              ++result.profile_reads;
            }
          }
          if(!range_tile(data.fixed_order_end,data.grammar.order.size(),first,count,node_cells))return false;
          for(uint64_t c=0;c<count;++c){
            if(!search_work.take())return false;
            const auto* cls=carrier.observations().class_info(first+c);const auto message=plane[size_t(data.root*width+c)];
            if(!cls||cls->reference>3||!cls->weight||!message.states||message.states>15||message.minimum==rs_envelope_infinity)
              return fail(err,errc::invalid_graph,first+c,"RS scaffold prefix root response is invalid");
            uint64_t closed{},weighted{};
            if(!checked_add(message.minimum,uint64_t(!(message.states&(1u<<cls->reference))),closed)||
               !checked_mul(closed,cls->weight,weighted)||!checked_add(sum,weighted,sum))
              return fail(err,errc::overflow,first+c,"RS scaffold prefix weighted bound overflows");
            ++completed_classes;
          }
          first+=count;
        }
        if(!search_work.take(0))return false;
        total=sum;return true;
      };
      const auto next_prefix_leaf=[&](bool& more,uint64_t& total) noexcept {
        more=false;
        for(;;){
          const auto cursor_begin=extra_work;
          const bool cursor_ready=[&]() noexcept {
            if(prefix_advance){
              for(;prefix_depth;--prefix_depth){
                if(!search_work.take())return false;
                auto& port=bound.ports[prefix_depth-1];auto& request=port.requested;
                const auto& partition=bound.partitions[size_t(port.partition_begin+request.partition)];
                if(++request.right<partition.count[1])break;
                request.right=0;
                if(++request.left<partition.count[0])break;
                request.left=0;
                if(++request.partition<port.partition_count)break;
                request.partition=0;
              }
              prefix_advance=false;
            }
            if(!prefix_depth)return search_work.take(0);
            ordinal=0;ordinal_available=true;
            for(size_t i=0;i<prefix_depth;++i){
              if(!search_work.take())return false;
              const auto& port=bound.ports[i];const auto& request=port.requested;
              const auto& partition=bound.partitions[size_t(port.partition_begin+request.partition)];
              uint64_t local{},offset{};
              if(!checked_mul(request.left,partition.count[1],local)||!checked_add(local,request.right,local)||
                 !checked_add(local,partition.metrics.derivation_offset,local))
                return fail(err,errc::overflow,i,"RS scaffold local prefix rank overflows");
              if(ordinal_available&&local){
                uint64_t next{};
                if(suffixes[i+1].available&&checked_mul(local,suffixes[i+1].value,offset)&&checked_add(ordinal,offset,next))ordinal=next;
                else{ordinal_available=false;ordinal=none;}
              }
            }
            const auto& request=bound.ports[prefix_depth-1].requested;
            frames[prefix_depth-1].identity=(prefix_depth==1||frames[prefix_depth-2].identity)&&
              !request.partition&&!request.left&&!request.right;
            return search_work.take(0);
          }();
          result.control_work+=extra_work-cursor_begin;
          if(!cursor_ready)return false;
          if(!prefix_depth)return true;
          const bool leaf=prefix_depth==bound.ports.size();const bool identity=frames[prefix_depth-1].identity;
          if(leaf&&identity){prefix_advance=true;continue;}
          const auto phase_begin=extra_work;
          const auto classes_begin=leaf?extra.fixed_classes_completed:result.bound_classes_completed;
          const auto cells_begin=leaf?extra.fixed_node_class_cells:result.bound_node_class_cells;
          const auto tiles_begin=leaf?extra.fixed_tiles:result.bound_tiles;
          rs_scaffold_prefix_metrics row{};uint64_t row_index=none,next_trace_copy{},next_prefix_copy{};
          row.parent=prefix_depth>1?frames[prefix_depth-2].row:none;
          row.depth=prefix_depth;row.part=prefix_depth-1;row.leaf=leaf;row.upper_bound=result.upper_bound;
          const auto& request=bound.ports[prefix_depth-1].requested;
          row.partition=request.partition;row.left=request.left;row.right=request.right;
          row.ordinal=ordinal;row.ordinal_available=ordinal_available;
          row.derivations=suffixes[prefix_depth].value;row.derivations_available=suffixes[prefix_depth].available;
          const bool attempted=[&]() noexcept {
            // Prepay final value-row update and decision controls before any
            // bound attempt; final partial-row recording cannot fail.
            if(!search_work.take(2))return false;
            if(trace){
              uint64_t placed_trace{},placed_prefix{};
              if(!checked_add(trace->copy_bytes,sizeof(row),placed_trace)||!checked_add(placed_trace,sizeof(row),next_trace_copy)||
                 !checked_add(result.prefix_trace_copy_bytes,sizeof(row),placed_prefix)||!checked_add(placed_prefix,sizeof(row),next_prefix_copy))
                return fail(err,errc::overflow,0,"RS scaffold prefix trace copies overflow");
              if(!trace->prefixes.push(row,err))return false;
              row_index=trace->prefixes.size()-1;trace->copy_bytes=placed_trace;
              result.prefix_trace_copy_bytes=placed_prefix;trace->memory->note_copy(sizeof(row));
            }
            if(prefix_depth>result.max_prefix_depth)result.max_prefix_depth=prefix_depth;
            if(leaf)++result.fixed_attempts;else ++result.bounds_attempted;
            return select_prefix(prefix_depth)&&cached_pass(leaf,total);
          }();
          row.work=extra_work-phase_begin;
          row.tiles=(leaf?extra.fixed_tiles:result.bound_tiles)-tiles_begin;
          row.classes_completed=(leaf?extra.fixed_classes_completed:result.bound_classes_completed)-classes_begin;
          row.node_class_cells=(leaf?extra.fixed_node_class_cells:result.bound_node_class_cells)-cells_begin;
          if(leaf)result.fixed_work+=row.work;else result.bound_work+=row.work;
          row.completed=row.lower_bound_available=attempted;
          if(attempted){row.lower_bound=total;row.pruned=!leaf&&total>=row.upper_bound;row.covered_count_available=true;}
          if(row.pruned){
            ++result.pruned_prefixes;row.covered_count_available=row.derivations_available;
            if(row.covered_count_available)row.covered_derivations=row.derivations-uint64_t(identity);
            if(result.prefix_pruned_count_available){
              uint64_t next{};
              if(row.covered_count_available&&checked_add(result.prefix_pruned_derivations,row.covered_derivations,next))result.prefix_pruned_derivations=next;
              else{result.prefix_pruned_count_available=false;result.prefix_pruned_derivations=0;}
            }
          }
          if(row_index!=none){
            trace->prefixes[size_t(row_index)]=row;trace->copy_bytes=next_trace_copy;
            result.prefix_trace_copy_bytes=next_prefix_copy;trace->memory->note_copy(sizeof(row));
          }
          if(!attempted)return false;
          frames[prefix_depth-1].row=row_index;
          if(leaf){prefix_advance=true;more=true;return true;}
          ++result.bounds_completed;
          if(row.pruned){prefix_advance=true;continue;}
          const auto descend_begin=extra_work;
          const bool descended=search_work.take();
          result.control_work+=extra_work-descend_begin;
          if(!descended)return false;
          auto& child=bound.ports[prefix_depth].requested;child.partition=child.left=child.right=0;
          frames[prefix_depth].row=none;++prefix_depth;
        }
      };
      for(;;){
        bool more{};uint64_t candidate_total{};bool tuple_ready{};
        if(mode==rs_scaffold_search_mode::prefix_bnb){tuple_ready=next_prefix_leaf(more,candidate_total);}
        else{
          const auto control_begin=extra_work;const bool advanced=advance(more);
          result.control_work+=extra_work-control_begin;
          if(!advanced){failed();return true;}
          if(!more){finish(rs_scaffold_optimize_stop::exhausted);return true;}
          ++result.fixed_attempts;const auto tuple_begin=extra_work;
          tuple_ready=select()&&pass(true,candidate_total,search_work,extra);
          result.fixed_work+=extra_work-tuple_begin;
        }
        if(!tuple_ready){failed();return true;}
        if(!more){finish(rs_scaffold_optimize_stop::exhausted);return true;}
        ++result.fixed_completed;
        if(result.visited_count_available){
          uint64_t next{};
          if(checked_add(result.visited_derivations,1,next))result.visited_derivations=next;
          else{result.visited_count_available=false;result.visited_derivations=0;}
        }
        if(candidate_total>=result.upper_bound)continue;
        ++result.provisional_gains;
        if(result.witness_attempts==result.max_extra_witnesses){
          if(!refresh()){failed();return true;}
          result.status=rs_status::incomplete;result.outcome=rs_scaffold_outcome::retained_incomplete;
          result.stop=rs_scaffold_optimize_stop::witness_limit;
          fail(result.stop_error,errc::resource_limit,result.max_extra_witnesses,"RS scaffold extra witness limit reached");
          return true;
        }
        ++result.witness_attempts;const auto witness_begin=extra_work;
        rs_fold candidate{};rs_joint_metrics emission{};rs_score_metrics verification{};uint64_t next_trace_copy{};
        const bool witness_ready=[&]() noexcept {
          // Final trace updates, owner handoff and retirement have no fallible
          // steps after their first mutation. Old/new output overlap is real.
          if(!search_work.take(controls))return false;
          if(trace&&!checked_add(trace->copy_bytes,trace_return_copy,next_trace_copy))
            return fail(err,errc::overflow,0,"RS scaffold optimizer trace copies overflow");
          rs_materialize_detail::tree chosen{query_memory};
          if(!snapshot(carrier,bound,data,false,chosen,search_work,extra))return false;
          ++result.emission_attempts;
          if(!candidate.emit_fixed_tree(carrier,chosen,output,query_memory,search_work,emission,rs_normalization::explicit_binary,err))return false;
          ++result.emissions_completed;++result.whole_score_attempts;
          const bool verified=candidate.score({remaining.work.max_work-extra_work},verification,err,&query_memory);
          if(verification.completed)++result.whole_scores_completed;
          if(!add(extra_work,verification.work,err)||!add(extra.verification_work,verification.work,err)||!verified||!search_work.take(0))return false;
          if(verification.score!=candidate_total||report.lower_bound>verification.score)
            return fail(err,errc::invalid_graph,0,"RS scaffold optimizer rows disagree with whole verification");
          return true;
        }();
        result.witness_work+=extra_work-witness_begin;
        const bool emission_counted=add(extra.materialized_nodes,emission.materialized_nodes,err)&&
          add(extra.materialized_clade_members,emission.materialized_clade_members,err)&&
          add(extra.topology_copy_bytes,emission.topology_copy_bytes,err);
        if(!emission_counted||!witness_ready||!refresh()){failed();return true;}
        uint64_t next_extra_copy{},next_total_copy{};
        if(!checked_add(extra.source_copy_bytes,sizeof(rs_score_metrics),next_extra_copy)||
           !checked_add(report.source_copy_bytes,next_extra_copy,next_total_copy)){
          fail(err,errc::overflow,0,"RS scaffold optimizer witness copies overflow");failed();return true;
        }
        if(trace){
          for(size_t i=0;i<bound.ports.size();++i){
            const auto& tuple=bound.ports[i].requested;auto& row=trace->parts[i];
            row.returned_partition=tuple.partition;row.returned_left=tuple.left;row.returned_right=tuple.right;
          }
          trace->copy_bytes=next_trace_copy;trace->memory->note_copy(trace_return_copy);
          result.trace_copy_bytes=next_trace_copy;
        }
        auto* retired=destination.storage_;destination.storage_=candidate.storage_;candidate.storage_=nullptr;rs_fold::release_backing(retired);
        result.verification=verification;result.upper_bound=verification.score;
        extra.source_copy_bytes=next_extra_copy;result.source_copy_bytes=next_total_copy;
        query_memory.note_copy(sizeof(rs_score_metrics));
        result.returned_identity=false;result.improved=true;++result.improvements;
        result.selected_derivation=ordinal;result.selected_derivation_available=ordinal_available;
        if(report.lower_bound==result.upper_bound){finish(rs_scaffold_optimize_stop::root_bound);return true;}
      }
    }
    return true;
  }();
  if(!optimization||!report.completed)refresh_trace();
  if(!complete)return failure();
  if(optimization)return optimization->outcome;
  report.status=rs_status::complete;report.outcome=rs_scaffold_outcome::complete;report.completed=true;
  return report.outcome;
}

rs_scaffold_outcome rs_part_family::scaffold_bounds(const rs_fold& carrier,const rs_fold* const* sources,size_t source_count,
    const rs_scaffold_part* parts,size_t part_count,rs_fold& destination,const load_options& output,
    memory_budget& memory,memory_budget& query_memory,rs_part_family_limits limits,rs_scaffold_metrics& report,
    error& err,rs_scaffold_trace* trace) noexcept {
  return scaffold_selected(carrier,sources,source_count,parts,part_count,destination,output,memory,query_memory,
    limits,report,err,trace,nullptr,rs_scaffold_search_mode::exhaustive);
}

rs_scaffold_outcome rs_part_family::scaffold_optimize(const rs_fold& carrier,const rs_fold* const* sources,size_t source_count,
    const rs_scaffold_part* parts,size_t part_count,rs_fold& destination,const load_options& output,
    memory_budget& memory,memory_budget& query_memory,rs_part_family_limits limits,uint64_t max_extra_witnesses,
    rs_scaffold_optimize_metrics& report,error& err,rs_scaffold_trace* trace) noexcept {
  return scaffold_optimize(carrier,sources,source_count,parts,part_count,destination,output,memory,query_memory,
    limits,max_extra_witnesses,rs_scaffold_search_mode::exhaustive,report,err,trace);
}

rs_scaffold_outcome rs_part_family::scaffold_optimize(const rs_fold& carrier,const rs_fold* const* sources,size_t source_count,
    const rs_scaffold_part* parts,size_t part_count,rs_fold& destination,const load_options& output,
    memory_budget& memory,memory_budget& query_memory,rs_part_family_limits limits,uint64_t max_extra_witnesses,
    rs_scaffold_search_mode mode,rs_scaffold_optimize_metrics& report,error& err,rs_scaffold_trace* trace) noexcept {
  report={};report.max_extra_witnesses=max_extra_witnesses;report.mode=mode;
  report.prefix_requested=mode==rs_scaffold_search_mode::prefix_bnb;
  const auto outcome=scaffold_selected(carrier,sources,source_count,parts,part_count,destination,output,memory,query_memory,
    limits,report.initial,err,trace,&report,mode);
  if(!report.initial.completed){
    const auto& initial=report.initial;
    report.status=initial.status;report.outcome=outcome;report.cancelled=report.cancelled||initial.cancelled;
    report.stop=report.cancelled?rs_scaffold_optimize_stop::cancelled:
      initial.status==rs_status::incomplete?rs_scaffold_optimize_stop::resource_limit:rs_scaffold_optimize_stop::invalid;
    report.stop_error=outcome==rs_scaffold_outcome::retained_incomplete?initial.stop_error:err;
    report.work=initial.work+report.setup_work;
    report.verification_work=initial.verification_work;report.materialized_nodes=initial.materialized_nodes;
    report.materialized_clade_members=initial.materialized_clade_members;report.topology_copy_bytes=initial.topology_copy_bytes;
    report.source_copy_bytes=initial.source_copy_bytes;report.trace_copy_bytes=initial.trace_copy_bytes;
    report.trace_capacity_bytes=initial.trace_capacity_bytes;report.trace_charge_bytes=initial.trace_charge_bytes;
    report.upper_bound=initial.upper_bound;
    report.lower_bound=initial.lower_bound;report.lower_bound_available=initial.lower_bound_available;
    report.witness_verified=initial.witness_verified;report.returned_identity=initial.returned_identity;
    if(initial.witness_verified){
      uint64_t copies{};
      if(!checked_add(initial.source_copy_bytes,sizeof(rs_score_metrics),copies)){
        fail(err,errc::overflow,0,"RS scaffold optimizer retained witness copies overflow");
        report.status=rs_status::invalid;report.outcome=rs_scaffold_outcome::unavailable;
        report.stop=rs_scaffold_optimize_stop::invalid;report.stop_error=err;
        rs_fold::release_backing(destination.storage_);destination.storage_=nullptr;
        report.upper_bound=report.lower_bound=0;report.lower_bound_available=false;
        report.witness_verified=report.returned_identity=false;
        return report.outcome;
      }
      report.verification=initial.verification;report.source_copy_bytes=copies;query_memory.note_copy(sizeof(rs_score_metrics));
      report.selected_derivation=0;report.selected_derivation_available=true;
    }
    if(initial.fixed_complete)report.visited_derivations=1;
  }
  return outcome;
}
} // namespace ogi_phylo
