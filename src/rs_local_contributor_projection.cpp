#include "rs_local_contributor_internal.hpp"
#include "rs_local_endpoint_decode_internal.hpp"

namespace ogi_phylo::rs_local_contributor_detail {
namespace {
bool add(uint64_t& value,uint64_t amount,error& err) noexcept {
  uint64_t next{};
  if(!checked_add(value,amount,next))return fail(err,errc::overflow,value,"local contribution accounting overflows");
  value=next;return true;
}
struct phase_meter {
  meter& work;uint64_t& phase;
  bool take(uint64_t amount=1) noexcept {
    const auto before=work.work;
    const bool ok=work.take(amount);
    return add(phase,work.work-before,work.err)&&ok;
  }
};
struct projection_observer {
  values& out;memory_budget& query;metrics& report;
  uint64_t output_begin,query_begin;
  projection_observer(values& v,memory_budget& q,metrics& r) noexcept
    :out{v},query{q},report{r},output_begin{v.memory.tracked_copy_bytes()},query_begin{q.tracked_copy_bytes()}{ }
  ~projection_observer(){
    const auto first=out.memory.tracked_copy_bytes()-output_begin;
    const auto second=&out.memory==&query?0:query.tracked_copy_bytes()-query_begin;
    report.copy_bytes=second>none-first?none:first+second;
    report.ports=out.ports.size();report.partitions=out.partitions.size();
    report.contexts=out.contexts.size();report.nodes=out.nodes.size();
    report.members=out.members.size();
  }
};
bool absorb(metrics& out,const metrics& nested,error& err) noexcept {
  out.cancelled=out.cancelled||nested.cancelled;
  return add(out.work,nested.work,err)&&add(out.member_work,nested.member_work,err)&&
    add(out.annotation_work,nested.annotation_work,err)&&add(out.comparison_work,nested.comparison_work,err);
}
struct reference {uint64_t id{};bool local{};};
bool check_splice(const splice& input,meter& work) noexcept {
  const auto count=input.local.nodes.size();
  const auto* cut=input.carrier->node(input.cut);uint64_t expected{};
  if(!count||count==__SIZE_MAX__||!cut||!cut->clade.count||!checked_mul(cut->clade.count,2,expected)||!expected||
     count!=expected-1||input.local.children.size()!=count-1||input.local_offsets.size()!=count+1||input.local_offsets[0]||
     input.local_offsets[count]!=input.local_members.size())
    return fail(work.err,errc::invalid_graph,input.cut,"local projection decoded dimensions differ from the current cut");
  for(size_t id=count;id-- >0;){
    if(!work.take())return false;
    const auto first=input.local_offsets[id],end=input.local_offsets[id+1];
    if(first>=end||end>input.local_members.size())
      return fail(work.err,errc::invalid_graph,id,"local projection decoded member range is invalid");
    for(uint64_t at=first;at<end;++at){
      if(!work.take())return false;
      if(input.local_members[size_t(at)]>=input.carrier->observations().leaf_count()||
         (at>first&&input.local_members[size_t(at-1)]>=input.local_members[size_t(at)]))
        return fail(work.err,errc::invalid_graph,id,"local projection decoded members are not canonical");
    }
    const auto& node=input.local.nodes[id];
    if(node.logical_leaf!=none){
      if(node.child_count||end-first!=1||input.local_members[size_t(first)]!=node.logical_leaf)
        return fail(work.err,errc::invalid_graph,id,"local projection decoded leaf membership differs");
      continue;
    }
    if(node.child_count!=2||node.children_begin>input.local.children.size()||
       input.local.children.size()-node.children_begin<2)
      return fail(work.err,errc::invalid_graph,id,"local projection decoded child span is invalid");
    const auto left=input.local.children[size_t(node.children_begin)],right=input.local.children[size_t(node.children_begin+1)];
    if(left<=id||right<=id||left>=count||right>=count||left==right)
      return fail(work.err,errc::invalid_graph,id,"local projection decoded child dependency is invalid");
    auto a=input.local_offsets[size_t(left)],b=input.local_offsets[size_t(right)],at=first;
    const auto a_end=input.local_offsets[size_t(left+1)],b_end=input.local_offsets[size_t(right+1)];
    while(a<a_end||b<b_end){
      if(!work.take())return false;
      uint64_t value{};
      if(a<a_end&&(b==b_end||input.local_members[size_t(a)]<input.local_members[size_t(b)]))value=input.local_members[size_t(a++)];
      else if(b<b_end&&(a==a_end||input.local_members[size_t(b)]<input.local_members[size_t(a)]))value=input.local_members[size_t(b++)];
      else return fail(work.err,errc::invalid_graph,id,"local projection decoded child members overlap");
      if(at>=end||input.local_members[size_t(at++)]!=value)
        return fail(work.err,errc::invalid_graph,id,"local projection decoded parent members differ");
    }
    if(at!=end)return fail(work.err,errc::invalid_graph,id,"local projection decoded parent members are incomplete");
  }
  auto cursor=input.carrier->begin_clade(input.cut);uint64_t rank{};
  if(input.local_offsets[1]!=cut->clade.count)
    return fail(work.err,errc::invalid_graph,input.cut,"local projection decoded root member count differs");
  for(uint64_t at=0;at<cut->clade.count;++at){
    if(!work.take())return false;
    if(!input.carrier->next_clade(cursor,rank)||rank!=input.local_members[size_t(at)])
      return fail(work.err,errc::invalid_graph,input.cut,"local projection decoded root changes current cut members");
  }
  if(!work.take())return false;
  return !input.carrier->next_clade(cursor,rank)||fail(work.err,errc::invalid_graph,input.cut,"local projection current cut member extent differs");
}
struct indexed_node {
  reference source{};
  uint64_t children[2]{none,none},logical_leaf{none},leaves{},port{none};
};
// These records index call-borrowed topology. They own no fold, source map or
// observation provider, and no index escapes projection.
struct composed_index {
  const rs_fold& carrier;const splice* replacement{};
  memory_budget& memory;buffer<indexed_node> nodes;
  explicit composed_index(const splice& s,memory_budget& m) noexcept
    :carrier{*s.carrier},replacement{&s},memory{m},nodes{m,true}{}
  explicit composed_index(const rs_fold& whole,memory_budget& m) noexcept
    :carrier{whole},memory{m},nodes{m,true}{}
  bool describe(reference ref,indexed_node& out,reference (&children)[2],meter& work) const noexcept {
    if(!work.take())return false;
    if(replacement&&!ref.local&&ref.id==replacement->cut)ref={0,true};
    out={};out.source=ref;
    if(ref.local){
      if(!replacement)return fail(work.err,errc::invalid_graph,ref.id,"local splice replacement is unavailable");
      const auto& input=*replacement;
      if(ref.id>=input.local.nodes.size()||ref.id+1>=input.local_offsets.size())
        return fail(work.err,errc::invalid_graph,ref.id,"local splice node is unavailable");
      const auto& node=input.local.nodes[size_t(ref.id)];out.logical_leaf=node.logical_leaf;
      const auto begin=input.local_offsets[size_t(ref.id)],end=input.local_offsets[size_t(ref.id+1)];
      if(begin>end||end>input.local_members.size())
        return fail(work.err,errc::invalid_graph,ref.id,"local splice member span is invalid");
      out.leaves=end-begin;
      if(node.logical_leaf!=none){
        if(node.child_count||out.leaves!=1)return fail(work.err,errc::invalid_graph,ref.id,"local splice terminal geometry differs");
        return true;
      }
      if(node.child_count!=2||node.children_begin>input.local.children.size()||
         input.local.children.size()-node.children_begin<2)
        return fail(work.err,errc::invalid_graph,ref.id,"local splice is not ordered binary");
      for(unsigned side=0;side<2;++side){
        if(!work.take())return false;
        const auto child=input.local.children[size_t(node.children_begin+side)];
        if(child<=ref.id||child>=input.local.nodes.size())
          return fail(work.err,errc::invalid_graph,child,"local splice child order is invalid");
        children[side]={child,true};
      }
      return true;
    }
    const auto* node=carrier.node(ref.id);
    if(!node)return fail(work.err,errc::invalid_graph,ref.id,"local splice carrier node is unavailable");
    out.logical_leaf=node->logical_leaf;out.leaves=node->clade.count;
    if(node->logical_leaf!=none){
      if(node->partition_count||out.leaves!=1)return fail(work.err,errc::invalid_graph,ref.id,"local splice carrier terminal geometry differs");
      return true;
    }
    if(node->partition_count!=1)return fail(work.err,errc::unsupported,ref.id,"local splice carrier is not fixed binary");
    const auto* part=carrier.partition(node->partitions_begin);
    if(!part||part->slot_count!=2||part->slots_begin>carrier.slot_count()||
       carrier.slot_count()-part->slots_begin<2)
      return fail(work.err,errc::unsupported,ref.id,"local splice carrier partition is not binary");
    for(unsigned side=0;side<2;++side){
      if(!work.take())return false;
      const auto* slot=carrier.slot(part->slots_begin+side);
      if(!slot||slot->alternative_count!=1)return fail(work.err,errc::unsupported,ref.id,"local splice carrier slot is not fixed");
      const auto child=carrier.alternative(slot->alternatives_begin);
      if(child>=ref.id)return fail(work.err,errc::invalid_graph,child,"local splice carrier child order is invalid");
      children[side]={child,false};
    }
    return true;
  }
  bool build(meter& work) noexcept {
    struct frame {uint64_t node{},next{};reference children[2]{};};
    buffer<frame> pending{memory,true};buffer<uint8_t> seen{memory,true};
    const auto expected=carrier.node_count(),leaves=carrier.observations().leaf_count();
    if(!expected||expected>__SIZE_MAX__||!leaves||leaves>__SIZE_MAX__)
      return fail(work.err,errc::invalid_graph,expected,"local splice carrier dimensions are unavailable");
    if(!work.take()||!nodes.reserve(size_t(expected),work.err)||!seen.resize(size_t(leaves),work.err))return false;
    uint64_t observed_leaves{};
    const auto append=[&](reference ref,uint64_t& id) noexcept {
      if(nodes.size()>=expected)return fail(work.err,errc::invalid_graph,nodes.size(),"local splice changes complete binary geometry");
      indexed_node node{};reference children[2]{};
      if(!describe(ref,node,children,work))return false;
      id=nodes.size();
      if(!nodes.push(node,work.err))return false;
      memory.note_copy(sizeof(node));
      if(node.logical_leaf!=none){
        if(!work.take()||node.logical_leaf>=leaves||seen[size_t(node.logical_leaf)])
          return work.err.code!=errc::none?false:fail(work.err,errc::invalid_graph,node.logical_leaf,"local splice repeats or changes a logical leaf");
        seen[size_t(node.logical_leaf)]=1;++observed_leaves;memory.note_copy(sizeof(uint8_t));
      }else{
        if(!pending.push({id,0,{children[0],children[1]}},work.err))return false;
        memory.note_copy(sizeof(frame));
      }
      return true;
    };
    uint64_t root{};if(!append({carrier.root(),false},root)||root)return false;
    while(!pending.empty()){
      if(!work.take())return false;
      const auto at=pending.size()-1;
      if(pending[at].next==2){pending.pop();continue;}
      const auto parent=pending[at].node,side=pending[at].next++;
      const auto child=pending[at].children[size_t(side)];uint64_t id{};
      if(!append(child,id))return false;
      nodes[size_t(parent)].children[size_t(side)]=id;memory.note_copy(sizeof(uint64_t));
    }
    if(nodes.size()!=expected||observed_leaves!=leaves)
      return fail(work.err,errc::invalid_graph,nodes.size(),"local splice complete member coverage differs");
    for(size_t i=nodes.size();i-- >0;){
      if(!work.take())return false;
      const auto& node=nodes[i];
      if(node.logical_leaf!=none)continue;
      if(node.children[0]<=i||node.children[1]<=i||node.children[0]>=nodes.size()||node.children[1]>=nodes.size())
        return fail(work.err,errc::invalid_graph,i,"local splice indexed children are invalid");
      uint64_t count{};
      if(!checked_add(nodes[size_t(node.children[0])].leaves,nodes[size_t(node.children[1])].leaves,count)||count!=node.leaves)
        return fail(work.err,errc::invalid_graph,i,"local splice indexed clade size differs");
    }
    return work.take(0);
  }
  bool same_members(uint64_t id,ogi::span<const uint64_t> expected,bool& equal,phase_meter& charge) const noexcept {
    equal=false;if(!charge.take())return false;
    if(id>=nodes.size())return fail(charge.work.err,errc::invalid_graph,id,"local splice member node is unavailable");
    const auto& node=nodes[size_t(id)];if(node.leaves!=expected.size())return true;
    if(node.source.local){
      if(!replacement)return fail(charge.work.err,errc::invalid_graph,id,"local splice replacement members are unavailable");
      const auto& input=*replacement;
      const auto first=input.local_offsets[size_t(node.source.id)];
      for(size_t i=0;i<expected.size();++i){
        if(!charge.take())return false;
        if(input.local_members[size_t(first)+i]!=expected[i])return true;
      }
    }else{
      auto cursor=carrier.begin_clade(node.source.id);uint64_t member{};
      for(size_t i=0;i<expected.size();++i){
        if(!charge.take())return false;
        if(!carrier.next_clade(cursor,member))return fail(charge.work.err,errc::invalid_graph,id,"local splice carrier clade ended early");
        if(member!=expected[i])return true;
      }
      if(!charge.take())return false;
      if(carrier.next_clade(cursor,member))return fail(charge.work.err,errc::invalid_graph,id,"local splice carrier clade has extra members");
    }
    equal=true;return true;
  }
  bool locate(ogi::span<const uint64_t> members,uint64_t& result,phase_meter& charge) const noexcept {
    result=none;
    for(size_t id=0;id<nodes.size();++id){
      bool equal{};if(!same_members(id,members,equal,charge))return false;
      if(!equal)continue;
      if(result!=none)return fail(charge.work.err,errc::invalid_graph,id,"local splice has ambiguous exact member geometry");
      result=id;
    }
    return true;
  }
  bool append_members(uint64_t id,values& out,range& result,phase_meter& charge) const noexcept {
    if(id>=nodes.size())return fail(charge.work.err,errc::invalid_graph,id,"local contribution child is unavailable");
    const auto& node=nodes[size_t(id)];result={out.members.size(),node.leaves};
    if(node.source.local){
      if(!replacement)return fail(charge.work.err,errc::invalid_graph,id,"local splice replacement members are unavailable");
      const auto& input=*replacement;
      const auto first=input.local_offsets[size_t(node.source.id)];
      for(uint64_t i=0;i<node.leaves;++i){
        if(!charge.take()||!out.members.push(input.local_members[size_t(first+i)],charge.work.err))return false;
        out.memory.note_copy(sizeof(uint64_t));
      }
    }else{
      auto cursor=carrier.begin_clade(node.source.id);uint64_t member{};
      for(uint64_t i=0;i<node.leaves;++i){
        if(!charge.take())return false;
        if(!carrier.next_clade(cursor,member))return fail(charge.work.err,errc::invalid_graph,id,"local contribution child clade ended early");
        if(!out.members.push(member,charge.work.err))return false;
        out.memory.note_copy(sizeof(uint64_t));
      }
      if(!charge.take())return false;
      if(carrier.next_clade(cursor,member))return fail(charge.work.err,errc::invalid_graph,id,"local contribution child clade has extra members");
    }
    return true;
  }
};
bool copy_members(const values& plan,range input,values& out,range& result,phase_meter& charge) noexcept {
  ogi::span<const uint64_t> members{};if(!member_view(plan,input,members,charge.work.err))return false;
  result={out.members.size(),members.size()};
  for(const auto member:members){
    if(!charge.take()||!out.members.push(member,charge.work.err))return false;
    out.memory.note_copy(sizeof(uint64_t));
  }
  return true;
}
bool annotate(const composed_index& tree,uint64_t root,uint64_t owner,const values& out,
    buffer<rs_conditional_annotation>& target,memory_budget& memory,phase_meter& charge,uint64_t& references) noexcept {
  struct frame {uint64_t node{},next{},ready[2]{none,none};};
  buffer<frame> pending{memory,true};
  const auto first=target.size();
  if(!pending.push({root},charge.work.err))return false;
  memory.note_copy(sizeof(frame));
  const auto finish=[&](rs_conditional_annotation node) noexcept {
    const auto id=target.size()-first;
    if(!target.push(node,charge.work.err))return false;
    // TARGET may be OUT.nodes or OUT.outside, both using OUT's provider.
    out.memory.note_copy(sizeof(node));pending.pop();
    if(!pending.empty()){
      auto& parent=pending[pending.size()-1];
      if(!parent.next||parent.next>2)return fail(charge.work.err,errc::invalid_graph,parent.node,"local annotation parent arity is invalid");
      parent.ready[size_t(parent.next-1)]=id;
    }
    return true;
  };
  while(!pending.empty()){
    if(!charge.take())return false;
    auto& current=pending[pending.size()-1];
    if(current.node>=tree.nodes.size())return fail(charge.work.err,errc::invalid_graph,current.node,"local annotation node is unavailable");
    const auto& node=tree.nodes[size_t(current.node)];
    if(!current.next&&node.port!=none){
      if(node.port>=out.ports.size()||node.port==owner||out.ports[size_t(node.port)].parent!=owner)
        return fail(charge.work.err,errc::invalid_graph,node.port,"local annotation reference is not an immediate selected child");
      if(!add(references,1,charge.work.err)||!finish({rs_conditional_annotation_kind::selected_reference,node.port,0,0}))return false;
      continue;
    }
    if(node.logical_leaf!=none){
      if(current.next)return fail(charge.work.err,errc::invalid_graph,current.node,"local annotation terminal acquired children");
      if(!finish({rs_conditional_annotation_kind::logical_leaf,node.logical_leaf,0,0}))return false;
      continue;
    }
    if(current.next<2){
      const auto child=node.children[size_t(current.next++)];
      if(!pending.push({child},charge.work.err))return false;
      memory.note_copy(sizeof(frame));
    }else{
      const auto left=current.ready[0],right=current.ready[1];
      if(left==none||right==none||!finish({rs_conditional_annotation_kind::binary,0,left,right}))return false;
    }
  }
  return charge.take(0);
}
bool project_index(const values& plan,composed_index& tree,values& out,memory_budget& query,
    const rs_context_limits& limits,metrics& report,error& err,meter& work) noexcept {
  phase_meter members{work,report.member_work},comparison{work,report.comparison_work},annotations{work,report.annotation_work};
  buffer<uint64_t> located{query,true},remap{query,true};
  if(!work.take()||!located.resize(plan.ports.size(),err)||!remap.resize(plan.ports.size(),err))return false;
  uint64_t present{};
  for(size_t p=0;p<plan.ports.size();++p){
    ogi::span<const uint64_t> set{};if(!member_view(plan,plan.ports[p].members,set,err))return false;
    uint64_t found{};if(!tree.locate(set,found,comparison))return false;
    if(found==none&&plan.ports[p].role==rs_conditional_port_role::mandatory)
      return fail(err,errc::unsupported,p,"local projection removes a mandatory PLAN clade");
    located[p]=found;remap[p]=found==none?none:present++;query.note_copy(2*sizeof(uint64_t));
  }
  const auto require=[&](range set) noexcept {
    ogi::span<const uint64_t> view{};if(!member_view(plan,set,view,err))return false;
    uint64_t found{};if(!tree.locate(view,found,comparison))return false;
    return found!=none||fail(err,errc::unsupported,0,"local projection removes exact primary or protected members");
  };
  if(!require(plan.primary))return false;
  for(const auto set:plan.protected_members)if(!require(set))return false;
  out.band=plan.band;out.limits=plan.limits;out.limits.kernel.cancellation={};out.revision=plan.revision;
  out.leaves=plan.leaves;out.sites=plan.sites;out.classes=plan.classes;out.legacy_origins=plan.legacy_origins;
  if(!copy_members(plan,plan.primary,out,out.primary,members))return false;
  for(const auto set:plan.protected_members){range copied{};
    if(!copy_members(plan,set,out,copied,members)||!out.protected_members.push(copied,err))return false;
    out.memory.note_copy(sizeof(copied));
  }
  for(size_t p=0;p<plan.ports.size();++p){
    if(located[p]==none)continue;
    if(!members.take())return false;
    auto row=plan.ports[p];row.expression_root=none;
    if(!copy_members(plan,row.members,out,row.members,members))return false;
    auto parent=row.parent;size_t steps{};
    while(parent!=none){
      if(!members.take()||parent>=plan.ports.size()||++steps>plan.ports.size())
        return err.code!=errc::none?false:fail(err,errc::invalid_graph,p,"local projection PLAN ancestry is invalid");
      if(remap[size_t(parent)]!=none)break;
      parent=plan.ports[size_t(parent)].parent;
    }
    row.parent=parent==none?none:remap[size_t(parent)];
    row.depth=row.parent==none?1:out.ports[size_t(row.parent)].depth+1;
    row.partitions={out.partitions.size(),1};
    if(!out.ports.push(row,err))return false;
    out.memory.note_copy(sizeof(row));
    const auto id=located[p];if(tree.nodes[size_t(id)].port!=none)return fail(err,errc::invalid_graph,p,"local projection repeats a PLAN clade");
    tree.nodes[size_t(id)].port=remap[p];query.note_copy(sizeof(uint64_t));
    // All surviving stable PLAN coordinates are installed before annotation.
    if(!out.partitions.push({},err))return false;
    out.memory.note_copy(sizeof(partition));
  }
  for(size_t p=0;p<plan.ports.size();++p){
    if(located[p]==none)continue;
    const auto ordinal=remap[p],root=located[p];const auto& node=tree.nodes[size_t(root)];
    if(node.logical_leaf!=none)return fail(err,errc::invalid_graph,p,"local projection PLAN port became terminal");
    partition part{};
    for(unsigned side=0;side<2;++side){
      const auto child=node.children[side];
      if(!tree.append_members(child,out,part.members[side],members))return false;
      part.contexts[side]={out.contexts.size(),1};context value{};
      value.nodes.first=out.nodes.size();value.origin_preorder=child;
      // One structural origin; neither diagnostic is a retained source index.
      value.first_origin=0;
      if(!annotate(tree,child,ordinal,out,out.nodes,query,annotations,report.references))return false;
      value.nodes.count=out.nodes.size()-value.nodes.first;
      if(!out.contexts.push(value,err))return false;
      out.memory.note_copy(sizeof(value));
    }
    out.partitions[size_t(out.ports[size_t(ordinal)].partitions.first)]=part;out.memory.note_copy(sizeof(part));
  }
  if(!annotate(tree,0,none,out,out.outside,query,annotations,report.references))return false;
  auto remaining=limits;
  if(report.work>limits.work.max_work)return fail(err,errc::overflow,report.work,"local projection work exceeds its allowance");
  remaining.work.max_work-=report.work;metrics checked{};
  const bool complete=validate(out,query,remaining,checked,err);
  if(!absorb(report,checked,err)||!complete||!work.take(0))return false;
  report.completed=true;return true;
}
}

bool splice::initialize(const rs_fold& source,uint64_t source_cut,const endpoint& selected,rs_context_limits limits,
    uint64_t& work_count,bool& cancelled,error& err) noexcept {
  carrier=nullptr;cut=none;local.nodes.clear();local.children.clear();local_offsets.clear();local_members.clear();
  meter work{limits,work_count,cancelled,err};
  if(!work.take(0))return false;
  const auto* root=source.node(source_cut);
  if(!source.usable()||source.root()==none||!root||!root->clade.count||root->clade.count!=selected.members.size())
    return fail(err,errc::invalid_graph,source_cut,"local splice needs an exact current carrier clade");
  auto cursor=source.begin_clade(source_cut);uint64_t member{};
  for(size_t i=0;i<selected.members.size();++i){
    if(!work.take())return false;
    if(selected.members[i]>=source.observations().leaf_count()||(i&&selected.members[i-1]>=selected.members[i])||
       !source.next_clade(cursor,member)||member!=selected.members[i])
      return fail(err,errc::invalid_graph,i,"local splice members differ from the exact current clade");
  }
  if(!work.take())return false;
  if(source.next_clade(cursor,member))return fail(err,errc::invalid_graph,source_cut,"local splice clade has extra members");
  if(!rs_local_endpoint_detail::decode_key({selected.words.data(),selected.words.size()},
      {selected.members.data(),selected.members.size()},local,memory,limits,work_count,cancelled,err))return false;
  const auto count=local.nodes.size();
  if(count==__SIZE_MAX__)return fail(err,errc::overflow,count,"local splice offset extent overflows");
  buffer<uint64_t> sizes{memory,true};
  if(!work.take()||!sizes.resize(count,err)||!local_offsets.resize(count+1,err))return false;
  for(size_t id=count;id-- >0;){
    if(!work.take())return false;
    const auto& node=local.nodes[id];uint64_t size{1};
    if(node.logical_leaf==none){
      if(node.child_count!=2||node.children_begin>local.children.size()||local.children.size()-node.children_begin<2)
        return fail(err,errc::invalid_graph,id,"local splice decoded arity differs");
      const auto left=local.children[size_t(node.children_begin)],right=local.children[size_t(node.children_begin+1)];
      if(left<=id||right<=id||left>=count||right>=count||!checked_add(sizes[size_t(left)],sizes[size_t(right)],size))
        return fail(err,errc::invalid_graph,id,"local splice decoded dependency differs");
    }
    sizes[id]=size;memory.note_copy(sizeof(uint64_t));
  }
  local_offsets[0]=0;memory.note_copy(sizeof(uint64_t));
  for(size_t id=0;id<count;++id){
    if(!work.take()||!checked_add(local_offsets[id],sizes[id],local_offsets[id+1]))
      return err.code!=errc::none?false:fail(err,errc::overflow,id,"local splice member storage overflows");
    memory.note_copy(sizeof(uint64_t));
  }
  if(local_offsets[count]>__SIZE_MAX__)
    return fail(err,errc::resource_limit,count,"local splice member storage exceeds address space");
  if(!local_members.resize(size_t(local_offsets[count]),err))return false;
  for(size_t id=count;id-- >0;){
    if(!work.take())return false;
    const auto& node=local.nodes[id];const auto first=local_offsets[id];
    if(node.logical_leaf!=none){local_members[size_t(first)]=node.logical_leaf;memory.note_copy(sizeof(uint64_t));continue;}
    const auto left=local.children[size_t(node.children_begin)],right=local.children[size_t(node.children_begin+1)];
    auto a=local_offsets[size_t(left)],b=local_offsets[size_t(right)];
    const auto a_end=local_offsets[size_t(left+1)],b_end=local_offsets[size_t(right+1)];uint64_t at=first;
    while(a<a_end||b<b_end){
      if(!work.take())return false;
      uint64_t value{};
      if(a<a_end&&(b==b_end||local_members[size_t(a)]<local_members[size_t(b)]))value=local_members[size_t(a++)];
      else if(b<b_end&&(a==a_end||local_members[size_t(b)]<local_members[size_t(a)]))value=local_members[size_t(b++)];
      else return fail(err,errc::invalid_graph,id,"local splice child member sets overlap");
      if(at>=local_offsets[id+1])return fail(err,errc::invalid_graph,id,"local splice member merge exceeds its extent");
      local_members[size_t(at++)]=value;memory.note_copy(sizeof(uint64_t));
    }
    if(at!=local_offsets[id+1])return fail(err,errc::invalid_graph,id,"local splice member merge is incomplete");
  }
  if(sizes[0]!=selected.members.size())return fail(err,errc::invalid_graph,0,"local splice decoded root membership differs");
  if(!work.take(0))return false;
  carrier=&source;cut=source_cut;return true;
}

bool project(const values& plan,const splice& input,values& out,memory_budget& query,
    rs_context_limits limits,metrics& report,error& err) noexcept {
  report={};
  if(&plan==&out)return fail(err,errc::invalid_graph,0,"local projection needs a separate value destination");
  out.clear();projection_observer observation{out,query,report};
  meter work{limits,report.work,report.cancelled,err};
  if(!work.take(0))return false;
  if(!input.carrier||input.cut==none||input.local.nodes.empty()||input.local.nodes.size()==__SIZE_MAX__||
     input.local_offsets.size()!=input.local.nodes.size()+1)
    return fail(err,errc::invalid_graph,0,"local projection splice is unavailable");
  if(plan.leaves!=input.carrier->observations().leaf_count()||plan.sites!=input.carrier->observations().site_count()||
     plan.classes!=input.carrier->observations().class_count())
    return fail(err,errc::invalid_graph,0,"local projection observation dimensions differ");
  metrics checked{};
  const bool valid=validate(plan,query,limits,checked,err);
  if(!absorb(report,checked,err)||!valid)return false;
  if(!check_splice(input,work))return false;
  composed_index tree{input,query};if(!tree.build(work))return false;
  return project_index(plan,tree,out,query,limits,report,err,work);
}

bool identity_from_carrier(const values& plan,const rs_fold& whole,values& out,memory_budget& query,
    rs_context_limits limits,metrics& report,error& err) noexcept {
  report={};
  if(&plan==&out)return fail(err,errc::invalid_graph,0,"local identity needs a separate value destination");
  if(&query==&plan.memory||&query==&out.memory)
    return fail(err,errc::invalid_graph,0,"local identity needs distinct query storage");
  out.clear();projection_observer observation{out,query,report};
  meter work{limits,report.work,report.cancelled,err};
  if(!work.take(0))return false;
  if(!whole.usable()||whole.root()==none)
    return fail(err,errc::invalid_graph,0,"local identity needs a complete fixed carrier");
  if(plan.leaves!=whole.observations().leaf_count()||plan.sites!=whole.observations().site_count()||
     plan.classes!=whole.observations().class_count())
    return fail(err,errc::invalid_graph,0,"local identity observation dimensions differ");
  metrics checked{};
  const bool valid=validate(plan,query,limits,checked,err);
  if(!absorb(report,checked,err)||!valid)return false;
  composed_index tree{whole,query};if(!tree.build(work))return false;
  return project_index(plan,tree,out,query,limits,report,err,work);
}
} // namespace ogi_phylo::rs_local_contributor_detail
