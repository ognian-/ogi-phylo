#include "rs_local_contributor_internal.hpp"

namespace ogi_phylo::rs_local_contributor_detail {
namespace {
bool add(uint64_t& out,uint64_t amount,error& err) noexcept {
  return checked_add(out,amount,out)||fail(err,errc::overflow,amount,"nested PLAN accounting overflows");
}
struct copies {
  values& output;memory_budget& query;metrics& report;uint64_t begin,temporary;
  ~copies(){
    const auto a=output.memory.tracked_copy_bytes()-begin,b=query.tracked_copy_bytes()-temporary;
    report.copy_bytes=b>none-a?none:a+b;
    report.ports=output.ports.size();report.partitions=output.partitions.size();report.contexts=output.contexts.size();
    report.nodes=output.nodes.size();report.members=output.members.size();
  }
};
}

bool normalize_nested_plan(const values& original,values& staged,uint64_t inserted_first,
    memory_budget& query,rs_induced_limits limits,metrics& report,buffer<uint64_t>& map,error& err) noexcept {
  report={};
  if(&original==&staged||&query==&original.memory||&query==&staged.memory||inserted_first!=original.ports.size()||
     staged.ports.size()<inserted_first||staged.ports.size()-inserted_first!=2||
     !limits.max_nodes||limits.max_nodes==none||!limits.max_edges||limits.max_edges==none)
    return fail(err,errc::invalid_graph,inserted_first,"nested PLAN normalization needs exact old input and two private appended children");
  copies observed{staged,query,report,staged.memory.tracked_copy_bytes(),query.tracked_copy_bytes()};
  meter work{limits.kernel,report.work,report.cancelled,err};
  const auto remaining=[&]() noexcept {auto result=limits.kernel;
    result.work.max_work=report.work<=result.work.max_work?result.work.max_work-report.work:0;return result;};
  const auto absorb=[&](const metrics& nested) noexcept {
    report.cancelled|=nested.cancelled;
    return add(report.work,nested.work,err)&&add(report.member_work,nested.member_work,err)&&
      add(report.annotation_work,nested.annotation_work,err)&&add(report.comparison_work,nested.comparison_work,err);
  };
  metrics checked{};const bool valid=validate(original,query,remaining(),checked,err);
  if(!absorb(checked)||!valid||!work.take())return false;
  if(staged.leaves!=original.leaves||staged.sites!=original.sites||staged.classes!=original.classes||
     staged.revision<=original.revision||staged.expressions.nodes.size()>limits.max_nodes||
     staged.expressions.edges.size()>limits.max_edges||original.expressions.nodes.size()>staged.expressions.nodes.size()||
     original.expressions.edges.size()>staged.expressions.edges.size())
    return fail(err,errc::invalid_graph,0,"nested PLAN staging binding or held expression ceiling differs");
  for(size_t i=0;i<original.expressions.nodes.size();++i){
    if(!work.take())return false;
    const auto& a=original.expressions.nodes[i];const auto& b=staged.expressions.nodes[i];
    if(a.kind!=b.kind||a.logical_leaf!=b.logical_leaf||a.children_begin!=b.children_begin||
       a.child_count!=b.child_count||a.members!=b.members||a.minimum_rank!=b.minimum_rank)
      return fail(err,errc::invalid_graph,i,"nested PLAN lost its exact old expression prefix");
  }
  for(size_t i=0;i<original.expressions.edges.size();++i){
    if(!work.take())return false;
    if(original.expressions.edges[i]!=staged.expressions.edges[i])
      return fail(err,errc::invalid_graph,i,"nested PLAN changed its old expression edges");
  }
  const auto equal_members=[&](const values& a,range x,const values& b,range y,bool& same) noexcept {
    same=false;if(!work.take())return false;
    if(!valid_range(x,a.members.size())||!valid_range(y,b.members.size()))
      return fail(err,errc::invalid_graph,0,"nested PLAN member range is invalid");
    if(x.count!=y.count)return true;
    for(uint64_t i=0;i<x.count;++i){if(!work.take())return false;
      if(a.members[size_t(x.first+i)]!=b.members[size_t(y.first+i)])return true;}
    same=true;return true;
  };
  // Compare every retained old product/context, not a score or one witness.
  bool same{};
  if(!equal_members(original,original.primary,staged,staged.primary,same))return false;
  if(!same||original.protected_members.size()!=staged.protected_members.size()||original.outside.size()!=staged.outside.size())
    return fail(err,errc::invalid_graph,0,"nested PLAN changed primary, protection or outside dimensions");
  for(size_t i=0;i<original.protected_members.size();++i){
    if(!equal_members(original,original.protected_members[i],staged,staged.protected_members[i],same))return false;
    if(!same)return fail(err,errc::invalid_graph,i,"nested PLAN changed exact protection members");
  }
  for(size_t i=0;i<original.outside.size();++i){
    if(!work.take())return false;
    const auto a=original.outside[i],b=staged.outside[i];
    if(a.kind!=b.kind||a.value!=b.value||a.left!=b.left||a.right!=b.right)
      return fail(err,errc::invalid_graph,i,"nested PLAN changed its complete old outside context");
  }
  uint64_t added_rows{},added_parent{none};
  for(size_t p=0;p<original.ports.size();++p){
    if(!work.take())return false;
    const auto& old=original.ports[p];const auto& next=staged.ports[p];bool same{};
    if(!equal_members(original,old.members,staged,next.members,same))return false;
    if(!same||old.role!=next.role||old.parent!=next.parent||old.preorder!=next.preorder||
       old.expression_root!=next.expression_root||!valid_range(next.partitions,staged.partitions.size())||
       next.partitions.count<old.partitions.count||next.partitions.count-old.partitions.count>1)
      return fail(err,errc::invalid_graph,p,"nested PLAN changed a retained old definition");
    const auto prefix=next.partitions.count-old.partitions.count;
    if(!add(added_rows,prefix,err))return false;
    if(prefix)added_parent=p;
    for(uint64_t q=0;q<old.partitions.count;++q){
      if(!work.take())return false;
      const auto& a=original.partitions[size_t(old.partitions.first+q)];
      const auto& b=staged.partitions[size_t(next.partitions.first+prefix+q)];
      for(unsigned side=0;side<2;++side){
        if(!equal_members(original,a.members[side],staged,b.members[side],same))return false;
        if(!same||a.contexts[side].count!=b.contexts[side].count||!valid_range(b.contexts[side],staged.contexts.size()))
          return fail(err,errc::invalid_graph,p,"nested PLAN lost a complete old product side");
        for(uint64_t c=0;c<a.contexts[side].count;++c){
          const auto& x=original.contexts[size_t(a.contexts[side].first+c)];
          const auto& y=staged.contexts[size_t(b.contexts[side].first+c)];
          if(!work.take())return false;
          if(x.nodes.count!=y.nodes.count||!valid_range(y.nodes,staged.nodes.size()))
            return fail(err,errc::invalid_graph,p,"nested PLAN lost a complete old context");
          for(uint64_t n=0;n<x.nodes.count;++n){
            if(!work.take())return false;
            const auto u=original.nodes[size_t(x.nodes.first+n)],v=staged.nodes[size_t(y.nodes.first+n)];
            if(u.kind!=v.kind||u.value!=v.value||u.left!=v.left||u.right!=v.right)
              return fail(err,errc::invalid_graph,p,"nested PLAN changed an old context language");
          }
        }
      }
    }
  }
  if(added_rows!=1)return fail(err,errc::invalid_graph,added_rows,"nested PLAN needs exactly one new parent product row");
  for(size_t p=inserted_first;p<staged.ports.size();++p){
    if(!work.take())return false;
    if(staged.ports[p].role!=rs_conditional_port_role::optional||staged.ports[p].parent!=added_parent)
      return fail(err,errc::invalid_graph,p,"nested PLAN children must retain optional roles under their split parent");
  }
  const auto count=staged.ports.size();
  buffer<uint64_t> parents{query,true},mapping{query,true},order{query,true},chain{query,true},depths{query,true};
  if(!parents.resize(count,err)||!mapping.resize(count,err)||!depths.resize(count,err)||
     !order.reserve(count,err)||!chain.reserve(count,err))return false;
  for(size_t p=0;p<count;++p){
    if(!work.take())return false;
    parents[p]=mapping[p]=none;query.note_copy(2*sizeof(uint64_t));
    const auto set=staged.ports[p].members;
    if(!set.count||!valid_range(set,staged.members.size()))return fail(err,errc::invalid_graph,p,"nested PLAN clade is empty or invalid");
    for(uint64_t i=0;i<set.count;++i){
      if(!work.take())return false;
      const auto leaf=staged.members[size_t(set.first+i)];
      if(leaf>=staged.leaves||(i&&staged.members[size_t(set.first+i-1)]>=leaf))
        return fail(err,errc::invalid_graph,p,"nested PLAN clade members are not canonical");
    }
  }
  const auto relation=[&](range a,range b,bool& subset,bool& overlap) noexcept {
    subset=true;overlap=false;uint64_t i{},j{};
    while(i<a.count&&j<b.count){
      if(!work.take())return false;
      const auto x=staged.members[size_t(a.first+i)],y=staged.members[size_t(b.first+j)];
      if(x==y){overlap=true;++i;++j;}else if(x<y){subset=false;++i;}else ++j;
    }
    if(i<a.count)subset=false;
    return true;
  };
  for(size_t p=0;p<count;++p)for(size_t q=0;q<p;++q){
    if(!work.take())return false;
    bool pq{},qp{},overlap{},ignored{};
    if(!relation(staged.ports[p].members,staged.ports[q].members,pq,overlap)||
       !relation(staged.ports[q].members,staged.ports[p].members,qp,ignored))return false;
    if(pq&&qp)return fail(err,errc::unsupported,p,"nested rich split repeats an existing exact child definition");
    if(overlap&&!pq&&!qp)return fail(err,errc::unsupported,p,"nested rich child crosses an existing PLAN clade");
    if(pq&&(parents[p]==none||staged.ports[q].members.count<staged.ports[size_t(parents[p])].members.count)){
      parents[p]=q;query.note_copy(sizeof(uint64_t));
    }
    if(qp&&(parents[q]==none||staged.ports[p].members.count<staged.ports[size_t(parents[q])].members.count)){
      parents[q]=p;query.note_copy(sizeof(uint64_t));
    }
  }
  // Insert an un-emitted ancestor chain immediately before its first reached
  // descendant, retaining the old relative definition order.
  for(size_t p=0;p<count;++p){
    if(!work.take())return false;
    if(mapping[p]!=none)continue;
    chain.clear();auto at=uint64_t(p);
    while(at!=none&&mapping[size_t(at)]==none){
      if(chain.size()>=count)return fail(err,errc::invalid_graph,p,"nested PLAN ancestry cycles");
      if(!work.take()||!chain.push(at,err))return false;
      query.note_copy(sizeof(uint64_t));at=parents[size_t(at)];
    }
    while(!chain.empty()){
      const auto old=chain[chain.size()-1];chain.pop();const auto parent=parents[size_t(old)];
      if(!work.take())return false;
      const auto depth=parent==none?uint64_t{0}:depths[size_t(parent)];
      if(!checked_add(depth,1,depths[size_t(old)]))return fail(err,errc::overflow,old,"nested PLAN depth overflows");
      mapping[size_t(old)]=order.size();query.note_copy(2*sizeof(uint64_t));
      if(!order.push(old,err))return false;
      query.note_copy(sizeof(uint64_t));
    }
  }
  for(size_t p=1;p<inserted_first;++p){
    if(!work.take())return false;
    if(mapping[p]<=mapping[p-1])return fail(err,errc::invalid_graph,p,"nested PLAN reordered retained relative definitions");
  }
  buffer<uint64_t> frozen_ports{query,true};
  buffer<port> ports{staged.memory,true};buffer<partition> partitions{staged.memory,true};
  buffer<context> contexts{staged.memory,true};buffer<rs_conditional_annotation> nodes{staged.memory,true},outside{staged.memory,true};
  const auto put=[&](auto& bank,const auto& value) noexcept {
    if(!work.take()||!bank.push(value,err))return false;
    staged.memory.note_copy(sizeof(value));return true;
  };
  for(const auto old_id:order){
    if(!work.take())return false;
    auto row=staged.ports[size_t(old_id)];const auto old_parts=row.partitions;
    if(!valid_range(old_parts,staged.partitions.size()))return fail(err,errc::invalid_graph,old_id,"nested PLAN partition span is invalid");
    row.parent=parents[size_t(old_id)]==none?none:mapping[size_t(parents[size_t(old_id)])];
    row.depth=depths[size_t(old_id)];row.partitions.first=partitions.size();row.compiled_revision=staged.revision;
    for(uint64_t q=0;q<old_parts.count;++q){
      auto part=staged.partitions[size_t(old_parts.first+q)];
      for(unsigned side=0;side<2;++side){
        const auto input=part.contexts[side];
        if(!valid_range(input,staged.contexts.size()))return fail(err,errc::invalid_graph,old_id,"nested PLAN context span is invalid");
        part.contexts[side].first=contexts.size();
        for(uint64_t c=0;c<input.count;++c){
          auto current=staged.contexts[size_t(input.first+c)];ogi::span<const rs_conditional_annotation> source{};
          if(!node_view(staged,current.nodes,source,err))return false;
          bool freeze=old_id>=inserted_first;
          for(const auto& node:source){
            if(!work.take())return false;
            if(node.kind==rs_conditional_annotation_kind::selected_reference){
              if(node.value>=count)return fail(err,errc::invalid_graph,node.value,"nested PLAN context reference is absent");
              if(parents[size_t(node.value)]!=old_id)freeze=true;
            }
          }
          current.nodes.first=nodes.size();
          if(freeze){
            for(const auto& node:source){
              if(!work.take())return false;
              if((node.kind==rs_conditional_annotation_kind::selected_reference&&node.value>=inserted_first)||
                 (node.kind==rs_conditional_annotation_kind::rich_reference&&node.value>=original.expressions.nodes.size()))
                return fail(err,errc::unsupported,old_id,"nested PLAN context freeze needs an exact old language or fixed seed");
            }
            auto bounded=limits;bounded.kernel=remaining();expression_metrics frozen{};uint64_t root{};
            const bool closed=append_context_expression(original,source,staged.expressions,query,bounded,frozen,root,err,0,&frozen_ports);
            report.cancelled|=frozen.cancelled;
            if(!add(report.work,frozen.work,err)||!add(report.annotation_work,frozen.work,err)||!closed)return false;
            current.nodes.count=1;
            if(!put(nodes,rs_conditional_annotation{rs_conditional_annotation_kind::rich_reference,root,0,0}))return false;
          }else{
            current.nodes.count=source.size();
            for(auto node:source){
              if(node.kind==rs_conditional_annotation_kind::selected_reference)node.value=mapping[size_t(node.value)];
              if(!put(nodes,node))return false;
            }
          }
          if(!put(contexts,current))return false;
        }
      }
      if(!put(partitions,part))return false;
    }
    if(!put(ports,row))return false;
  }
  for(auto node:staged.outside){
    if(node.kind==rs_conditional_annotation_kind::selected_reference){
      if(node.value>=count||parents[size_t(node.value)]!=none)
        return fail(err,errc::invalid_graph,node.value,"nested PLAN outside reference is not a root definition");
      node.value=mapping[size_t(node.value)];
    }
    if(!put(outside,node))return false;
  }
  if(!work.take(5))return false;
  staged.ports=static_cast<buffer<port>&&>(ports);staged.partitions=static_cast<buffer<partition>&&>(partitions);
  staged.contexts=static_cast<buffer<context>&&>(contexts);staged.nodes=static_cast<buffer<rs_conditional_annotation>&&>(nodes);
  staged.outside=static_cast<buffer<rs_conditional_annotation>&&>(outside);
  checked={};const bool compacted=compact_expressions(staged,query,remaining(),checked,err);
  if(!absorb(checked)||!compacted)return false;
  checked={};const bool normalized=validate(staged,query,remaining(),checked,err);
  if(!absorb(checked)||!normalized||!work.take(0))return false;
  map=static_cast<buffer<uint64_t>&&>(mapping);report.completed=true;return true;
}
} // namespace ogi_phylo::rs_local_contributor_detail
