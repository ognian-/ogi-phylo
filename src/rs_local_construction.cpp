#include <ogi_phylo/rs_local_construction.hpp>
#include <ogi/fallible_sort_u64.hpp>

namespace ogi_phylo {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
struct construction_meter {
  const rs_context_limits& limits;uint64_t& work;bool& cancelled;error& err;
  bool take(uint64_t& phase,uint64_t n=1) noexcept {
    if(limits.cancellation.stop_requested()){
      cancelled=true;return fail(err,errc::resource_limit,work,"RS original construction cancelled");
    }
    if(work>limits.work.max_work||n>limits.work.max_work-work)
      return fail(err,errc::resource_limit,work,"RS original construction work limit reached");
    work+=n;phase+=n;return true;
  }
};
bool fixed_children(const rs_fold& source,uint64_t id,uint64_t (&children)[2],error& err) noexcept {
  const auto* node=source.node(id);
  if(!node||node->logical_leaf!=none||node->partition_count!=1)
    return fail(err,errc::unsupported,id,"RS original binding requires fixed binary forms");
  const auto* partition=source.partition(node->partitions_begin);
  if(!partition||partition->slot_count!=2)
    return fail(err,errc::unsupported,id,"RS original binding requires binary partitions");
  for(unsigned side=0;side<2;++side){
    const auto* slot=source.slot(partition->slots_begin+side);
    if(!slot||slot->alternative_count!=1)
      return fail(err,errc::unsupported,id,"RS original binding requires fixed child slots");
    children[side]=source.alternative(slot->alternatives_begin);
    if(children[side]>=id||!source.node(children[side]))
      return fail(err,errc::invalid_graph,id,"RS original binding child order is invalid");
  }
  return true;
}
}

bool rs_local_construction::initialize(const graph& source,const load_options& options,
    rs_normalization normalization,rs_chart_band band,rs_context_limits limits,
    rs_local_construction_metrics& report,error& err) noexcept {
  report={};report.band=band;report.attempted=true;report.normalization.normalization=normalization;
  if(attempted_)return fail(err,errc::invalid_graph,0,"RS original construction initialized twice");
  attempted_=true;
  if(!options.memory||options.memory==source.memory||!source.finalized||source.root>=source.nodes.size()||
     !band.min_leaves||band.min_leaves>band.max_leaves)
    return fail(err,errc::invalid_graph,0,"RS original construction needs private storage, a finalized tree and a positive band");
  if(normalization!=rs_normalization::lexical_left_comb&&normalization!=rs_normalization::input_order_left_comb)
    return fail(err,errc::unsupported,0,"RS original construction normalization is unsupported");
  if(source.nodes.size()>options.max_nodes||source.edges.size()>options.max_edges||
     source.nodes.size()>__SIZE_MAX__||source.edges.size()>__SIZE_MAX__)
    return fail(err,errc::resource_limit,0,"RS original construction exceeds graph limits");
  const auto& ua=source.nodes[source.root];
  if(ua.kind!=node_kind::ua||ua.outgoing_count!=1||source.edges.size()!=source.nodes.size()-1)
    return fail(err,errc::unsupported,source.root,"RS original construction needs one reference-UA tree attachment");
  auto& memory=*options.memory;const auto copies_before=memory.tracked_copy_bytes();
  construction_meter meter{limits,report.work,report.cancelled,err};
  const bool completed=[&]() noexcept {
    if(!meter.take(report.selection_work,0))return false;
    // Check the observation owner's semantics precondition before interpreting
    // original adjacency or logical-name multiplicities.
    if(!validate_semantics(source,options,err))return false;
    original_=buffer<rs_local_original_node>{memory};children_=buffer<uint64_t>{memory};
    members_=buffer<uint64_t>{memory};selected_=buffer<uint64_t>{memory};
    frozen_=buffer<uint64_t>{memory};plan_=buffer<rs_conditional_port_spec>{memory};
    if(!original_.resize(size_t(source.nodes.size()),err)||!children_.reserve(size_t(source.edges.size()),err))return false;
    ua_=source.root;report.original_nodes=source.nodes.size();report.original_edges=source.edges.size();
    for(size_t i=0;i<original_.size();++i){
      if(!meter.take(report.selection_work))return false;
      const auto& in=source.nodes[i];auto& out=original_[i];
      out.source_id=in.source_id;out.kind=in.kind;out.children_begin=children_.size();out.children_count=in.outgoing_count;
      memory.note_copy(sizeof(rs_local_original_node));
      if(i!=ua_&&in.incoming_count!=1)
        return fail(err,errc::unsupported,i,"RS original construction requires one parent per node");
      for(uint64_t j=0;j<in.outgoing_count;++j){
        if(!meter.take(report.selection_work)||!children_.push(source.edges[source.outgoing[in.outgoing_begin+j]].child,err))return false;
        memory.note_copy(sizeof(uint64_t));
      }
    }
    for(size_t i=0;i<original_.size();++i)for(uint64_t j=0;j<original_[i].children_count;++j){
      if(!meter.take(report.selection_work))return false;
      original_[size_t(children_[size_t(original_[i].children_begin+j)])].parent=i;
    }
    root_=children_[size_t(original_[size_t(ua_)].children_begin)];
    for(uint64_t order=source.topological.size();order-- >0;){
      if(!meter.take(report.selection_work))return false;
      const auto id=source.topological[order];auto& out=original_[size_t(id)];
      if(!out.children_count){
        const auto& in=source.nodes[id];out.logical_count=in.sample_count?in.sample_count:uint64_t(in.compat_sample_present);
        if(!out.logical_count)return fail(err,errc::invalid_graph,id,"RS original terminal has no logical name");
      }else for(uint64_t j=0;j<out.children_count;++j){
        if(!meter.take(report.selection_work))return false;
        const auto child=children_[size_t(out.children_begin+j)];
        if(!checked_add(out.logical_count,original_[size_t(child)].logical_count,out.logical_count))
          return fail(err,errc::overflow,id,"RS original logical leaf count overflows");
      }
    }
    report.logical_leaves=original_[size_t(root_)].logical_count;
    if(!report.logical_leaves||report.logical_leaves>__SIZE_MAX__)
      return fail(err,errc::resource_limit,report.logical_leaves,"RS original logical universe exceeds address space");
    struct frame {uint64_t node{},next{};bool covered{};};
    buffer<frame> stack{memory,true};buffer<uint64_t> terminals{memory,true};uint64_t visited{},logical_at{};
    const auto enter=[&](uint64_t id,bool covered) noexcept {
      if(!meter.take(report.selection_work))return false;
      auto& row=original_[size_t(id)];row.logical_begin=logical_at;++visited;
      if(!covered&&row.logical_count>=2&&row.logical_count<report.logical_leaves&&
         row.logical_count>=band.min_leaves&&row.logical_count<=band.max_leaves){
        if(!selected_.push(id,err))return false;
        memory.note_copy(sizeof(uint64_t));covered=true;
      }
      if(!row.children_count){
        if(!terminals.push(id,err)||!checked_add(logical_at,row.logical_count,logical_at))
          return err.code!=errc::none?false:fail(err,errc::overflow,id,"RS original leaf interval overflows");
        memory.note_copy(sizeof(uint64_t));
      }
      if(!stack.push({id,0,covered},err))return false;
      memory.note_copy(sizeof(frame));return true;
    };
    if(!enter(root_,false))return false;
    while(!stack.empty()){
      if(!meter.take(report.selection_work))return false;
      auto& active=stack[stack.size()-1];const auto& row=original_[size_t(active.node)];
      if(active.next<row.children_count){
        const auto child=children_[size_t(row.children_begin+active.next++)];
        const bool covered=active.covered;if(!enter(child,covered))return false;
      }else{
        if(logical_at<row.logical_begin||logical_at-row.logical_begin!=row.logical_count)
          return fail(err,errc::invalid_graph,active.node,"RS original subtree interval is inconsistent");
        stack.pop();
      }
    }
    if(visited!=source.nodes.size()-1||logical_at!=report.logical_leaves)
      return fail(err,errc::invalid_graph,visited,"RS original display does not cover its tree");
    // Candidate discovery is complete here, before any binary form exists.
    const bool normalized=carrier_.initialize(source,options,normalization,
      {limits.work.max_work-report.work},report.normalization,err);
    report.normalization_work=report.normalization.work;report.work+=report.normalization_work;
    if(!normalized||!meter.take(report.binding_work,0))return false;
    if(carrier_.observations().leaf_count()!=report.logical_leaves)
      return fail(err,errc::invalid_graph,0,"RS normalization changed the logical universe");
    if(carrier_.observations().class_count()>limits.max_classes)
      return fail(err,errc::resource_limit,carrier_.observations().class_count(),"RS original construction exceeds its class limit");
    buffer<uint64_t> canonical_to_original{memory,true};
    if(!members_.reserve(size_t(report.logical_leaves),err)||
       !canonical_to_original.resize(size_t(report.logical_leaves),err))return false;
    for(auto& rank:canonical_to_original){if(!meter.take(report.binding_work))return false;rank=none;}
    const auto compare_name=[&](text_ref input,uint64_t rank,int& order) noexcept {
      if(!meter.take(report.binding_work))return false;
      const auto name=carrier_.name(rank);const auto common=input.size<name.size?input.size:uint64_t(name.size);order=0;
      for(uint64_t i=0;i<common;++i){
        if(!meter.take(report.binding_work))return false;
        const auto a=source.strings[input.offset+i],b=name.data[size_t(i)];
        if(a!=b){order=a<b?-1:1;return true;}
      }
      order=input.size<name.size?-1:input.size>name.size?1:0;return true;
    };
    for(const auto id:terminals){
      auto& row=original_[size_t(id)];const auto& in=source.nodes[id];
      if(members_.size()!=row.logical_begin)
        return fail(err,errc::invalid_graph,id,"RS original terminal order changed");
      for(uint64_t j=0;j<row.logical_count;++j){
        const auto input=in.sample_count?source.samples[in.samples_begin+j]:in.compat_sample;
        uint64_t first{},last=report.logical_leaves;
        while(first<last){const auto middle=first+(last-first)/2;int order{};
          if(!compare_name(input,middle,order))return false;
          if(order>0)first=middle+1;else last=middle;
        }
        int order{};
        if(first==report.logical_leaves)return fail(err,errc::invalid_graph,id,"RS original logical name disappeared");
        if(!compare_name(input,first,order))return false;
        if(order||canonical_to_original[size_t(first)]!=none)
          return fail(err,errc::invalid_graph,id,"RS original name binding is not a bijection");
        canonical_to_original[size_t(first)]=members_.size();
        if(!members_.push(first,err))return false;
        memory.note_copy(sizeof(uint64_t));
        if(first<row.first_rank)row.first_rank=first;
      }
    }
    for(uint64_t order=source.topological.size();order-- >0;){
      if(!meter.take(report.binding_work))return false;
      auto& row=original_[size_t(source.topological[order])];
      for(uint64_t j=0;j<row.children_count;++j){
        if(!meter.take(report.binding_work))return false;
        const auto rank=original_[size_t(children_[size_t(row.children_begin+j)])].first_rank;
        if(rank<row.first_rank)row.first_rank=rank;
      }
    }
    struct interval {uint64_t first{},last{};};
    buffer<interval> intervals{memory,true};buffer<uint64_t> binding_order{memory,true};
    if(carrier_.node_count()>__SIZE_MAX__||!intervals.resize(size_t(carrier_.node_count()),err)||
       !binding_order.reserve(size_t(carrier_.node_count()),err))return false;
    for(uint64_t id=0;id<carrier_.node_count();++id){
      if(!meter.take(report.binding_work))return false;
      const auto* node=carrier_.node(id);auto& span=intervals[size_t(id)];
      if(node->logical_leaf!=none){
        if(node->logical_leaf>=canonical_to_original.size()||canonical_to_original[size_t(node->logical_leaf)]==none)
          return fail(err,errc::invalid_graph,id,"RS normalized leaf has no original member");
        span.first=span.last=canonical_to_original[size_t(node->logical_leaf)];
      }else{
        uint64_t child[2]{};if(!fixed_children(carrier_,id,child,err))return false;
        const auto left=intervals[size_t(child[0])],right=intervals[size_t(child[1])];
        span.first=left.first<right.first?left.first:right.first;span.last=left.last>right.last?left.last:right.last;
      }
      // Distinct ranks plus exact span/cardinality equality prove membership
      // of EVERY original DFS terminal in this contiguous interval.
      if(span.last-span.first+1==node->clade.count){
        if(!binding_order.push(id,err))return false;
        memory.note_copy(sizeof(uint64_t));
      }
    }
    struct binding_sort {const rs_fold& carrier;const buffer<interval>& spans;construction_meter& meter;uint64_t& phase;}
      binding{carrier_,intervals,meter,report.binding_work};
    if(!ogi::fallible_sort_u64(binding_order.data(),binding_order.size(),[](void* raw,uint64_t a,uint64_t b,int& order) noexcept {
      auto& c=*static_cast<binding_sort*>(raw);if(!c.meter.take(c.phase))return false;
      const auto x=c.spans[size_t(a)].first,y=c.spans[size_t(b)].first;
      const auto ac=c.carrier.node(a)->clade.count,bc=c.carrier.node(b)->clade.count;
      order=x<y?-1:x>y?1:ac<bc?-1:ac>bc?1:0;return true;
    },&binding))return false;
    for(size_t i=0;i<original_.size();++i){
      if(i==ua_)continue;
      auto& row=original_[i];size_t first{},last=binding_order.size();
      while(first<last){
        if(!meter.take(report.binding_work))return false;
        const auto middle=first+(last-first)/2;const auto id=binding_order[middle];
        const auto begin=intervals[size_t(id)].first,count=carrier_.node(id)->clade.count;
        if(begin<row.logical_begin||(begin==row.logical_begin&&count<row.logical_count))first=middle+1;else last=middle;
      }
      if(first==binding_order.size())return fail(err,errc::invalid_graph,i,"RS original clade has no normalized binding");
      const auto id=binding_order[first];const auto span=intervals[size_t(id)];
      if(span.first!=row.logical_begin||carrier_.node(id)->clade.count!=row.logical_count||
         span.last-span.first+1!=row.logical_count)
        return fail(err,errc::invalid_graph,i,"RS normalization changed original clade members");
      row.normalized_form=id;
    }
    struct selected_sort {const buffer<rs_local_original_node>& rows;construction_meter& meter;uint64_t& phase;}
      selected{original_,meter,report.binding_work};
    if(!ogi::fallible_sort_u64(selected_.data(),selected_.size(),[](void* raw,uint64_t a,uint64_t b,int& order) noexcept {
      auto& c=*static_cast<selected_sort*>(raw);if(!c.meter.take(c.phase))return false;
      const auto& x=c.rows[size_t(a)];const auto& y=c.rows[size_t(b)];
      order=x.logical_count>y.logical_count?-1:x.logical_count<y.logical_count?1:x.first_rank<y.first_rank?-1:x.first_rank>y.first_rank?1:0;return true;
    },&selected))return false;
    buffer<uint8_t> covered{memory,true};if(!covered.resize(size_t(report.logical_leaves),err)||!plan_.reserve(selected_.size(),err))return false;
    for(const auto id:selected_){
      if(!meter.take(report.binding_work))return false;
      const auto& row=original_[size_t(id)];const auto* normalized_node=carrier_.node(row.normalized_form);
      if(row.normalized_form==carrier_.root()||!normalized_node||normalized_node->logical_leaf!=none)
        return fail(err,errc::invalid_graph,id,"RS selected original clade is not a proper normalized part");
      if(!plan_.push({row.normalized_form,rs_conditional_port_role::mandatory},err))return false;
      memory.note_copy(sizeof(rs_conditional_port_spec));
      for(uint64_t j=0;j<row.logical_count;++j){
        if(!meter.take(report.binding_work))return false;
        const auto rank=members_[size_t(row.logical_begin+j)];
        if(covered[size_t(rank)])return fail(err,errc::invalid_graph,id,"RS selected original clades overlap");
        covered[size_t(rank)]=1;++report.covered_leaves;
      }
    }
    for(uint64_t rank=0;rank<report.logical_leaves;++rank){
      if(!meter.take(report.binding_work))return false;
      if(!covered[size_t(rank)]){if(!frozen_.push(rank,err))return false;memory.note_copy(sizeof(uint64_t));}
    }
    report.parts=plan_.size();report.frozen_leaves=frozen_.size();report.no_ports=plan_.empty();
    // Identity is this exact normalized scaffold with each bound original
    // subtree unchanged. Score all original weighted patterns and UA once.
    if(!meter.take(report.verification_work,0))return false;
    const bool verified=carrier_.score({limits.work.max_work-report.work},report.identity,err);
    report.verification_work+=report.identity.work;report.work+=report.identity.work;
    if(!verified||!meter.take(report.verification_work,0))return false;
    report.identity_verified=true;return true;
  }();
  report.copy_bytes=memory.tracked_copy_bytes()-copies_before;report.completed=completed;
  ready_=completed;metrics_=report;return completed;
}

bool rs_local_construction::inspect(rs_local_construction_metrics& out,error& err) const noexcept {
  if(!ready_)return fail(err,errc::invalid_graph,0,"RS original construction is not ready");
  out=metrics_;return true;
}
} // namespace ogi_phylo
