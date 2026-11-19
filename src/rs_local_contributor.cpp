#include "rs_local_contributor_internal.hpp"
#include "rs_local_endpoint_decode_internal.hpp"
#include "rs_local_seam_factor_internal.hpp"
#include <ogi/fallible_sort_u64.hpp>

namespace ogi_phylo::rs_local_contributor_detail {
namespace {
bool add(uint64_t& out,uint64_t n,error& err) noexcept {
  return checked_add(out,n,out)||fail(err,errc::overflow,0,"local contributor counter overflows");
}
template<class T> bool append(buffer<T>& out,const T& value,memory_budget& memory,meter& work) noexcept {
  if(!work.take()||!out.push(value,work.err))return false;
  memory.note_copy(sizeof(T));return true;
}
bool sorted_members(const values& v,range r,meter& work) noexcept {
  if(!r.count||!valid_range(r,v.members.size()))
    return fail(work.err,errc::invalid_graph,r.first,"local contributor member range is empty or invalid");
  for(uint64_t i=0;i<r.count;++i){
    if(!work.take())return false;
    const auto x=v.members[size_t(r.first+i)];
    if(x>=v.leaves||(i&&v.members[size_t(r.first+i-1)]>=x))
      return fail(work.err,errc::invalid_graph,i,"local contributor members are not unique canonical ranks");
  }
  return true;
}
// Intersection and containment use complete sorted values, never counts/hash.
bool relation(const values& v,range a,range b,bool& subset,bool& overlap,meter& work) noexcept {
  subset=true;overlap=false;uint64_t i{},j{};
  while(i<a.count&&j<b.count){
    if(!work.take())return false;
    const auto x=v.members[size_t(a.first+i)],y=v.members[size_t(b.first+j)];
    if(x==y){overlap=true;++i;++j;}
    else if(x<y){subset=false;++i;}else ++j;
  }
  if(i<a.count)subset=false;
  return true;
}
bool exact_union(const values& v,range a,range b,range expected,meter& work) noexcept {
  uint64_t i{},j{},at{};
  while(i<a.count||j<b.count){
    if(!work.take())return false;
    uint64_t x{};
    if(i<a.count&&(j==b.count||v.members[size_t(a.first+i)]<v.members[size_t(b.first+j)]))x=v.members[size_t(a.first+i++)];
    else if(j<b.count&&(i==a.count||v.members[size_t(b.first+j)]<v.members[size_t(a.first+i)]))x=v.members[size_t(b.first+j++)];
    else return fail(work.err,errc::invalid_graph,at,"local contributor partition children overlap");
    if(at>=expected.count||v.members[size_t(expected.first+at)]!=x)
      return fail(work.err,errc::invalid_graph,at,"local contributor partition does not cover its port");
    ++at;
  }
  return at==expected.count||fail(work.err,errc::invalid_graph,at,"local contributor partition omits members");
}
bool collect_members(const rs_fold& source,uint64_t cut,values& out,range& result,meter& work) noexcept {
  const auto* node=source.node(cut);
  if(!node||!node->clade.count)return fail(work.err,errc::invalid_graph,cut,"local contributor clade is unavailable");
  result={uint64_t(out.members.size()),node->clade.count};
  auto cursor=source.begin_clade(cut);uint64_t rank{};
  for(uint64_t i=0;i<result.count;++i){
    if(!work.take()||!source.next_clade(cursor,rank)||!append(out.members,rank,out.memory,work))
      return work.err.code!=errc::none?false:fail(work.err,errc::invalid_graph,cut,"local contributor member traversal ended early");
  }
  if(!work.take())return false;
  return !source.next_clade(cursor,rank)||fail(work.err,errc::invalid_graph,cut,"local contributor member traversal exceeds extent");
}
// Legacy selected paths require every ancestor link to mandatory definitions.
// A closed rich branch may instead prove the actual mandatory descendants
// directly; annotation validation admits that narrow optional-ancestor bypass.
bool required_references(const values& v,buffer<uint8_t>& required,memory_budget& query,meter& work) noexcept {
  if(!required.resize(v.ports.size(),work.err))return false;
  for(size_t p=0;p<v.ports.size();++p){
    if(!work.take())return false;
    const auto& row=v.ports[p];
    if((row.role!=rs_conditional_port_role::mandatory&&row.role!=rs_conditional_port_role::optional)||
       (row.parent!=none&&row.parent>=p))
      return fail(work.err,errc::invalid_graph,p,"local contributor required-reference ancestry is invalid");
  }
  for(size_t p=v.ports.size();p;--p){
    if(!work.take())return false;
    const auto at=p-1;const auto& row=v.ports[at];
    if(row.role==rs_conditional_port_role::mandatory){required[at]=1;query.note_copy(sizeof(uint8_t));}
    if(required[at]&&row.parent!=none){required[size_t(row.parent)]=1;query.note_copy(sizeof(uint8_t));}
  }
  return true;
}
rs_context_limits remaining(const meter& work) noexcept {
  auto result=work.limits;
  result.work.max_work=work.work<=result.work.max_work?result.work.max_work-work.work:0;
  return result;
}
bool absorb_expression(const expression_metrics& input,meter& work,metrics& report) noexcept {
  report.cancelled|=input.cancelled;
  return add(report.work,input.work,work.err)&&add(report.annotation_work,input.work,work.err);
}
// A closed rich language has no mutable selected-ref links. Required live PLAN
// mandatory definitions need a universal topological anchor in EVERY display.
bool rich_members(const values& v,expression_query& expressions,uint64_t root,uint64_t owner,
    buffer<uint64_t>& members,buffer<uint8_t>* anchored,
    memory_budget& query,meter& work,metrics& report) noexcept {
  expression_metrics measured{};
  const bool extracted=expressions.members(root,query,remaining(work),members,measured,work.err);
  if(!absorb_expression(measured,work,report)||!extracted)return false;
  if(members.empty())return fail(work.err,errc::invalid_graph,root,"local contributor rich reference is empty");
  for(size_t p=0;p<v.ports.size();++p){
    if(!work.take())return false;
    if(v.ports[p].role!=rs_conditional_port_role::mandatory||p==owner)continue;
    // Only descendants can be implicit links. PLAN validation separately proves
    // exact laminar membership and parent-before-child relative ancestry.
    auto parent=v.ports[p].parent;bool descendant=owner==none;
    while(parent!=none&&!descendant){
      if(!work.take())return false;
      if(parent==owner)descendant=true;
      else parent=v.ports[size_t(parent)].parent;
    }
    if(!descendant)continue;
    const auto set=v.ports[p].members;uint64_t i{},j{};bool overlap{},inside=true;
    while(i<set.count&&j<members.size()){
      if(!work.take())return false;
      const auto a=v.members[size_t(set.first+i)],b=members[size_t(j)];
      if(a==b){overlap=true;++i;++j;}else if(a<b){inside=false;++i;}else ++j;
    }
    if(i<set.count)inside=false;
    if(!overlap)continue;
    if(!inside)return fail(work.err,errc::invalid_graph,p,"local contributor rich reference crosses a required PLAN clade");
    expression_metrics checked{};bool all{};
    const bool proved=expressions.clade_all(root,v.members.data()+size_t(set.first),
      size_t(set.count),remaining(work),checked,all,work.err);
    if(!absorb_expression(checked,work,report)||!proved)return false;
    if(!all)return fail(work.err,errc::invalid_graph,p,"local contributor rich reference removes a mandatory PLAN clade in some display");
    if(anchored){(*anchored)[p]=1;query.note_copy(sizeof(uint8_t));}
  }
  return true;
}
bool annotation(const values& v,expression_query& expressions,ogi::span<const rs_conditional_annotation> nodes,
    uint64_t owner,range expected,bool outside,const buffer<uint8_t>& required,
    memory_budget& query,meter& work,metrics& report) noexcept {
  if(nodes.empty()||!nodes.data)return fail(work.err,errc::invalid_graph,owner,"local contributor annotation is empty");
  buffer<uint8_t> parents{query,true},referenced{query,true},anchored{query,true};buffer<uint64_t> expanded{query,true};
  if(!parents.resize(nodes.size(),work.err)||!referenced.resize(v.ports.size(),work.err)||
     (!v.expressions.nodes.empty()&&!anchored.resize(v.ports.size(),work.err)))return false;
  for(size_t i=0;i<nodes.size();++i){
    if(!work.take())return false;
    const auto& n=nodes[i];
    if(n.kind==rs_conditional_annotation_kind::binary){
      if(n.value||n.left>=i||n.right>=i||n.left==n.right||parents[size_t(n.left)]||parents[size_t(n.right)])
        return fail(work.err,errc::invalid_graph,i,"local contributor binary annotation has invalid ownership");
      parents[size_t(n.left)]=parents[size_t(n.right)]=1;
    }else if(n.kind==rs_conditional_annotation_kind::logical_leaf){
      if(n.left||n.right||n.value>=v.leaves)
        return fail(work.err,errc::invalid_graph,i,"local contributor annotation leaf is invalid");
      if(!append(expanded,n.value,query,work))return false;
    }else if(n.kind==rs_conditional_annotation_kind::selected_reference){
      if(n.left||n.right||n.value>=v.ports.size()||referenced[size_t(n.value)]||
          v.ports[size_t(n.value)].parent!=owner)
        return fail(work.err,errc::invalid_graph,i,"local contributor annotation reference is not an immediate child");
      referenced[size_t(n.value)]=1;
      if(!add(report.references,1,work.err))return false;
      const auto members=v.ports[size_t(n.value)].members;
      for(uint64_t at=0;at<members.count;++at)
        if(!append(expanded,v.members[size_t(members.first+at)],query,work))return false;
    }else if(n.kind==rs_conditional_annotation_kind::rich_reference){
      if(n.left||n.right)return fail(work.err,errc::invalid_graph,i,"local contributor rich reference has annotation children");
      buffer<uint64_t> members{query,true};
      if(!rich_members(v,expressions,n.value,owner,members,&anchored,query,work,report))return false;
      for(const auto member:members)if(!append(expanded,member,query,work))return false;
      // The universal proof above allows closed rich fragments to carry their
      // immediate mandatory descendants without inventing independent choices.
      for(size_t p=0;p<v.ports.size();++p){
        if(!work.take())return false;
        if(v.ports[p].role!=rs_conditional_port_role::mandatory||v.ports[p].parent!=owner)continue;
        const auto set=v.ports[p].members;uint64_t a{},b{};
        while(a<set.count&&b<members.size()){
          if(!work.take())return false;
          const auto x=v.members[size_t(set.first+a)],y=members[size_t(b)];
          if(x==y){++a;++b;}else if(x>y)++b;else break;
        }
        if(a==set.count){referenced[p]=1;query.note_copy(sizeof(uint8_t));}
      }
    }else return fail(work.err,errc::malformed,i,"local contributor annotation kind is invalid");
  }
  for(size_t i=0;i<nodes.size();++i){
    if(!work.take())return false;
    if(bool(parents[i])!=(i+1<nodes.size()))
      return fail(work.err,errc::invalid_graph,i,"local contributor annotation is unreachable or has an extra root");
  }
  struct order_state {meter& work;};order_state order{work};
  const auto compare=[](void* opaque,uint64_t a,uint64_t b,int& result) noexcept {
    auto& state=*static_cast<order_state*>(opaque);
    if(!state.work.take())return false;
    result=a<b?-1:a>b?1:0;return true;
  };
  if(!ogi::fallible_sort_u64(expanded.data(),expanded.size(),compare,&order))return false;
  const auto count=outside?v.leaves:expected.count;
  if(expanded.size()!=count)return fail(work.err,errc::invalid_graph,owner,"local contributor annotation member count differs");
  for(uint64_t at=0;at<count;++at){
    if(!work.take())return false;
    const auto wanted=outside?at:v.members[size_t(expected.first+at)];
    if(expanded[size_t(at)]!=wanted)return fail(work.err,errc::invalid_graph,at,"local contributor annotation changes complete members");
  }
  for(size_t p=0;p<v.ports.size();++p){
    if(!work.take())return false;
    if(v.ports[p].parent!=owner||!required[p])continue;
    bool inside=outside,overlap=outside;
    if(!outside&&!relation(v,v.ports[p].members,expected,inside,overlap,work))return false;
    if(!overlap||(inside&&referenced[p]))continue;
    if(v.ports[p].role==rs_conditional_port_role::optional&&!v.expressions.nodes.empty()){
      // A closed old branch may bypass a new OPTIONAL ancestor. Every actual
      // mandatory descendant reached on this side must remain one complete
      // universally proved clade; other selected ancestor paths stay dynamic.
      bool bypass=true;
      for(size_t d=0;d<v.ports.size();++d){
        if(!work.take())return false;
        if(v.ports[d].role!=rs_conditional_port_role::mandatory)continue;
        auto ancestor=v.ports[d].parent;bool below{};
        while(ancestor!=none){
          if(!work.take())return false;
          if(ancestor==p){below=true;break;}
          ancestor=v.ports[size_t(ancestor)].parent;
        }
        if(!below)continue;
        bool contained=outside,touched=outside;
        if(!outside&&!relation(v,v.ports[d].members,expected,contained,touched,work))return false;
        if(touched&&(!contained||!anchored[d])){bypass=false;break;}
      }
      if(bypass)continue;
    }
    return fail(work.err,errc::invalid_graph,p,"local contributor annotation removes a global mandatory reference path");
  }
  return true;
}
template<class T> bool copy_buffer(buffer<T>& out,const buffer<T>& in,memory_budget& memory,meter& work) noexcept {
  if(!out.reserve(in.size(),work.err))return false;
  for(const auto& x:in)if(!append(out,x,memory,work))return false;
  return true;
}
bool same_range_values(const values& a,range x,const values& b,range y,meter& work,bool& same) noexcept {
  same=false;if(x.count!=y.count)return true;
  if(!valid_range(x,a.members.size())||!valid_range(y,b.members.size()))
    return fail(work.err,errc::invalid_graph,0,"local contributor comparison member span is invalid");
  for(uint64_t i=0;i<x.count;++i){if(!work.take())return false;
    if(a.members[size_t(x.first+i)]!=b.members[size_t(y.first+i)])return true;}
  same=true;return true;
}
bool same_annotations(const values& a,range x,const values& b,range y,meter& work,bool& same) noexcept {
  same=false;if(x.count!=y.count)return true;
  if(!valid_range(x,a.nodes.size())||!valid_range(y,b.nodes.size()))
    return fail(work.err,errc::invalid_graph,0,"local contributor comparison node span is invalid");
  for(uint64_t i=0;i<x.count;++i){if(!work.take())return false;
    const auto& n=a.nodes[size_t(x.first+i)];const auto& m=b.nodes[size_t(y.first+i)];
    if(n.kind!=m.kind||n.value!=m.value||n.left!=m.left||n.right!=m.right)return true;}
  same=true;return true;
}
void observe(const values& v,metrics& report) noexcept {
  report.ports=v.ports.size();report.partitions=v.partitions.size();report.contexts=v.contexts.size();
  report.nodes=v.nodes.size();report.members=v.members.size();
}
}

bool valid_range(range r,uint64_t size) noexcept {return r.first<=size&&r.count<=size-r.first;}
void values::clear() noexcept {
  band={};limits={};revision=leaves=sites=classes=legacy_origins=0;primary={};
  protected_members.clear();ports.clear();partitions.clear();contexts.clear();nodes.clear();outside.clear();members.clear();expressions.clear();
}
bool member_view(const values& v,range r,ogi::span<const uint64_t>& out,error& err) noexcept {
  if(!valid_range(r,v.members.size())||r.count>__SIZE_MAX__)
    return fail(err,errc::invalid_graph,r.first,"local contributor member span is invalid");
  out={r.count?v.members.data()+size_t(r.first):nullptr,size_t(r.count)};return true;
}
bool node_view(const values& v,range r,ogi::span<const rs_conditional_annotation>& out,error& err) noexcept {
  if(!valid_range(r,v.nodes.size())||r.count>__SIZE_MAX__)
    return fail(err,errc::invalid_graph,r.first,"local contributor annotation span is invalid");
  out={r.count?v.nodes.data()+size_t(r.first):nullptr,size_t(r.count)};return true;
}
bool copy(values& out,const values& in,rs_context_limits limits,metrics& report,error& err) noexcept {
  report={};if(&out==&in)return fail(err,errc::invalid_graph,0,"local contributor copy needs a distinct owner");
  const auto before=out.memory.tracked_copy_bytes();out.clear();meter work{limits,report.work,report.cancelled,err};
  const bool done=[&]() noexcept {
    if(!work.take())return false;
    out.band=in.band;out.limits=in.limits;out.limits.kernel.cancellation={};out.revision=in.revision;out.leaves=in.leaves;out.sites=in.sites;
    out.classes=in.classes;out.legacy_origins=in.legacy_origins;out.primary=in.primary;
    return copy_buffer(out.protected_members,in.protected_members,out.memory,work)&&
      copy_buffer(out.ports,in.ports,out.memory,work)&&copy_buffer(out.partitions,in.partitions,out.memory,work)&&
      copy_buffer(out.contexts,in.contexts,out.memory,work)&&copy_buffer(out.nodes,in.nodes,out.memory,work)&&
      copy_buffer(out.outside,in.outside,out.memory,work)&&copy_buffer(out.members,in.members,out.memory,work)&&
      copy_buffer(out.expressions.nodes,in.expressions.nodes,out.memory,work)&&
      copy_buffer(out.expressions.edges,in.expressions.edges,out.memory,work)&&work.take(0);
  }();
  observe(out,report);report.copy_bytes=out.memory.tracked_copy_bytes()-before;report.completed=done;return done;
}

bool compact_expressions(values& v,memory_budget& query,rs_context_limits limits,metrics& report,error& err) noexcept {
  report={};meter work{limits,report.work,report.cancelled,err};
  if(&query==&v.memory)return fail(err,errc::invalid_graph,0,"local expression compaction needs private scratch");
  const auto a=v.memory.tracked_copy_bytes(),b=query.tracked_copy_bytes();
  const bool done=[&]() noexcept {
    const auto count=v.expressions.nodes.size();
    if(!work.take())return false;
    if(!count){
      if(!v.expressions.edges.empty())return fail(err,errc::invalid_graph,0,"empty expression bank owns edges");
    }
    buffer<uint8_t> reached{query,true};buffer<uint64_t> mapping{query,true};
    if(!reached.resize(count,err))return false;
    const auto mark=[&](uint64_t root) noexcept {
      if(root==none)return true;
      if(!work.take())return false;
      if(root>=count)return fail(err,errc::invalid_graph,root,"local expression compaction root is absent");
      reached[size_t(root)]=1;query.note_copy(sizeof(uint8_t));return true;
    };
    for(const auto& row:v.ports){if(!work.take()||!mark(row.expression_root))return false;}
    for(const auto& node:v.nodes){if(!work.take())return false;
      if(node.kind==rs_conditional_annotation_kind::rich_reference&&!mark(node.value))return false;}
    for(const auto& node:v.outside){if(!work.take())return false;
      if(node.kind==rs_conditional_annotation_kind::rich_reference&&!mark(node.value))return false;}
    uint64_t nodes{},edges{};
    for(size_t id=count;id-- >0;){
      if(!work.take())return false;
      if(!reached[id])continue;
      const auto& node=v.expressions.nodes[id];
      if(node.children_begin>v.expressions.edges.size()||node.child_count>v.expressions.edges.size()-node.children_begin)
        return fail(err,errc::invalid_graph,id,"local expression compaction edge span is invalid");
      if(!add(nodes,1,err)||!add(edges,node.child_count,err))return false;
      for(uint64_t c=0;c<node.child_count;++c){
        if(!work.take())return false;
        const auto child=v.expressions.edges[size_t(node.children_begin+c)];
        if(child>=id)return fail(err,errc::invalid_graph,id,"local expression compaction dependency is not postorder");
        reached[size_t(child)]=1;query.note_copy(sizeof(uint8_t));
      }
    }
    if(nodes==count&&edges==v.expressions.edges.size())return work.take(0);
    if(nodes>__SIZE_MAX__||edges>__SIZE_MAX__)
      return fail(err,errc::overflow,nodes,"local expression compacted extent overflows");
    expression_bank staged{v.memory};
    if(!mapping.resize(count,err)||!staged.nodes.reserve(size_t(nodes),err)||!staged.edges.reserve(size_t(edges),err))return false;
    for(size_t id=0;id<count;++id){
      if(!work.take())return false;
      mapping[id]=none;query.note_copy(sizeof(uint64_t));
      if(!reached[id])continue;
      auto node=v.expressions.nodes[id];const auto begin=node.children_begin;node.children_begin=staged.edges.size();
      for(uint64_t c=0;c<node.child_count;++c){
        if(!work.take())return false;
        const auto child=v.expressions.edges[size_t(begin+c)];
        if(child>=id||mapping[size_t(child)]==none)
          return fail(err,errc::invalid_graph,id,"local expression compaction lost a dependency");
        if(!append(staged.edges,mapping[size_t(child)],v.memory,work))return false;
      }
      mapping[id]=staged.nodes.size();query.note_copy(sizeof(uint64_t));
      if(!append(staged.nodes,node,v.memory,work))return false;
    }
    uint64_t writes=v.ports.size();
    if(!add(writes,v.nodes.size(),err)||!add(writes,v.outside.size(),err)||!work.take(writes))return false;
    // All roots and dependencies were proved above. Publication below cannot
    // allocate or fail, and every actual stored coordinate is charged.
    for(auto& row:v.ports)if(row.expression_root!=none){
      row.expression_root=mapping[size_t(row.expression_root)];v.memory.note_copy(sizeof(uint64_t));}
    for(auto& node:v.nodes)if(node.kind==rs_conditional_annotation_kind::rich_reference){
      node.value=mapping[size_t(node.value)];v.memory.note_copy(sizeof(uint64_t));}
    for(auto& node:v.outside)if(node.kind==rs_conditional_annotation_kind::rich_reference){
      node.value=mapping[size_t(node.value)];v.memory.note_copy(sizeof(uint64_t));}
    v.expressions.nodes=static_cast<buffer<rs_induced_node>&&>(staged.nodes);
    v.expressions.edges=static_cast<buffer<uint64_t>&&>(staged.edges);
    return work.take(0);
  }();
  const auto x=v.memory.tracked_copy_bytes()-a,y=query.tracked_copy_bytes()-b;
  report.copy_bytes=y>none-x?none:x+y;report.annotation_work=report.work;
  report.completed=done;observe(v,report);return done;
}

bool validate(const values& v,memory_budget& query,rs_context_limits limits,metrics& report,error& err) noexcept {
  report={};meter work{limits,report.work,report.cancelled,err};
  const bool done=[&]() noexcept {
    if(!work.take())return false;
    if(&query==&v.memory)return fail(err,errc::invalid_graph,0,"local contributor validation needs distinct query storage");
    if(!v.revision||!v.leaves||!v.sites||!v.classes||v.classes>limits.max_classes||!limits.tile_classes||limits.tile_classes>64||
       !v.band.min_leaves||v.band.min_leaves>v.band.max_leaves||!v.limits.max_sources||v.limits.max_sources>64||
       !v.limits.max_options||v.limits.max_options>64||!v.limits.max_derivations||v.limits.max_derivations>100000||
       v.legacy_origins>64||!v.limits.kernel.work.max_work||!v.limits.kernel.max_classes||!v.limits.kernel.tile_classes||v.limits.kernel.tile_classes>64)
      return fail(err,errc::malformed,0,"local contributor dimensions or policy is invalid");
    expression_query expressions{query};
    if(!v.expressions.nodes.empty()){
      expression_metrics expression_check{};
      const bool expressions_valid=expressions.prepare(v.expressions,v.leaves,remaining(work),expression_check,err);
      if(!absorb_expression(expression_check,work,report)||!expressions_valid)return false;
    }else if(!v.expressions.edges.empty())
      return fail(err,errc::invalid_graph,0,"local contributor empty expression bank owns edges");
    if(!sorted_members(v,v.primary,work)||v.primary.count==v.leaves)
      return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"local contributor primary must be proper");
    for(const auto r:v.protected_members)if(!sorted_members(v,r,work))return false;
    // Contexts may refer to later descendant ports. Admit all member ranges
    // before inspecting any annotation so malformed future spans cannot read
    // outside the owned bank.
    for(const auto& row:v.ports)if(!sorted_members(v,row.members,work))return false;
    buffer<uint8_t> required{query,true};
    if(!required_references(v,required,query,work))return false;
    uint64_t next_partition{},next_context{},next_node{};
    for(size_t p=0;p<v.ports.size();++p){
      if(!work.take())return false;
      const auto& row=v.ports[p];
      if(!sorted_members(v,row.members,work)||(row.members.count==v.leaves&&!(p==0&&has_whole_envelope(v)))||
         row.members.count<v.band.min_leaves||row.members.count>v.band.max_leaves||
         !row.partitions.count||row.partitions.first!=next_partition||!valid_range(row.partitions,v.partitions.size())||
         (row.role!=rs_conditional_port_role::mandatory&&row.role!=rs_conditional_port_role::optional)||
         (row.parent!=none&&row.parent>=p)||!row.depth||!row.family_revision||
         row.family_revision>row.compiled_revision||row.compiled_revision>v.revision)
        return err.code!=errc::none?false:fail(err,errc::invalid_graph,p,"local contributor PLAN row is invalid");
      uint64_t closest=none;
      for(size_t q=0;q<p;++q){
        bool pq{},overlap{},qp{},ignored{};
        if(!relation(v,row.members,v.ports[q].members,pq,overlap,work)||
           !relation(v,v.ports[q].members,row.members,qp,ignored,work))return false;
        if(overlap&&!pq&&!qp)return fail(err,errc::invalid_graph,p,"local contributor PLAN clades overlap without nesting");
        if(pq&&qp)return fail(err,errc::invalid_graph,p,"local contributor PLAN repeats a complete clade");
        if(qp)return fail(err,errc::invalid_graph,p,"local contributor PLAN is not parent-before-child");
        if(pq&&(closest==none||v.ports[q].members.count<v.ports[size_t(closest)].members.count))closest=q;
      }
      if(closest!=row.parent||row.depth!=(closest==none?1:v.ports[size_t(closest)].depth+1))
        return fail(err,errc::invalid_graph,p,"local contributor PLAN parent/depth differs from exact members");
      if(row.role==rs_conditional_port_role::optional&&row.parent==none)
        return fail(err,errc::invalid_graph,p,"local contributor optional port needs a selected parent");
      uint64_t products{};
      for(uint64_t at=0;at<row.partitions.count;++at){
        if(!work.take())return false;
        const auto& part=v.partitions[size_t(row.partitions.first+at)];
        if(!sorted_members(v,part.members[0],work)||!sorted_members(v,part.members[1],work)||
           !exact_union(v,part.members[0],part.members[1],row.members,work))return false;
        for(unsigned side=0;side<2;++side){
          const auto span=part.contexts[side];
          if(!span.count||span.count>v.limits.max_options||span.first!=next_context||!valid_range(span,v.contexts.size()))
            return fail(err,errc::invalid_graph,p,"local contributor side context range exceeds its policy");
          for(uint64_t c=0;c<span.count;++c){
            if(!work.take())return false;
            const auto& context=v.contexts[size_t(span.first+c)];
            if(context.nodes.first!=next_node||!valid_range(context.nodes,v.nodes.size()))
              return fail(err,errc::invalid_graph,c,"local contributor context node ranges are not complete and ordered");
            ogi::span<const rs_conditional_annotation> nodes{};
            if(!node_view(v,context.nodes,nodes,err)||!annotation(v,expressions,nodes,p,part.members[side],false,required,query,work,report))return false;
            next_node+=context.nodes.count;
          }
          next_context+=span.count;
        }
        uint64_t product{};
        if(!checked_mul(part.contexts[0].count,part.contexts[1].count,product))
          return fail(err,errc::overflow,p,"local contributor per-partition product overflows");
        if(!add(products,product,err))return false;
      }
      if(row.expression_root!=none){
        buffer<uint64_t> members{query,true};
        if(!rich_members(v,expressions,row.expression_root,p,members,nullptr,query,work,report))return false;
        if(members.size()!=row.members.count)
          return fail(err,errc::invalid_graph,p,"local contributor complete-family expression member count differs");
        for(size_t i=0;i<members.size();++i){
          if(!work.take())return false;
          if(members[i]!=v.members[size_t(row.members.first+i)])
            return fail(err,errc::invalid_graph,p,"local contributor complete-family expression changes exact members");
        }
      }
      if(products>v.limits.max_derivations)
        return fail(err,errc::resource_limit,p,"local contributor per-port product limit reached");
      next_partition+=row.partitions.count;
    }
    if(next_partition!=v.partitions.size()||next_context!=v.contexts.size()||next_node!=v.nodes.size())
      return fail(err,errc::invalid_graph,0,"local contributor value banks have unused or missing records");
    if(!annotation(v,expressions,{v.outside.data(),v.outside.size()},none,{},true,required,query,work,report))return false;
    return work.take(0);
  }();
  observe(v,report);report.completed=done;return done;
}

bool equal(const values& a,const values& b,rs_context_limits limits,metrics& report,bool& same,error& err) noexcept {
  report={};same=false;meter work{limits,report.work,report.cancelled,err};
  const bool done=[&]() noexcept {
    if(!work.take())return false;
    if(a.leaves!=b.leaves||a.sites!=b.sites||a.classes!=b.classes||a.band.min_leaves!=b.band.min_leaves||
       a.band.max_leaves!=b.band.max_leaves||a.ports.size()!=b.ports.size()||a.partitions.size()!=b.partitions.size()||
       a.contexts.size()!=b.contexts.size()||a.nodes.size()!=b.nodes.size()||a.outside.size()!=b.outside.size()||
       a.protected_members.size()!=b.protected_members.size()||a.expressions.nodes.size()!=b.expressions.nodes.size()||
       a.expressions.edges.size()!=b.expressions.edges.size()||a.limits.max_sources!=b.limits.max_sources||
       a.limits.max_options!=b.limits.max_options||a.limits.max_derivations!=b.limits.max_derivations||
       a.limits.kernel.work.max_work!=b.limits.kernel.work.max_work||a.limits.kernel.max_classes!=b.limits.kernel.max_classes||
       a.limits.kernel.tile_classes!=b.limits.kernel.tile_classes)return true;
    // Numeric bank coordinates are themselves owned values. Comparing every
    // record prevents an equal root ordinal from masking a changed language.
    for(size_t i=0;i<a.expressions.nodes.size();++i){
      if(!work.take())return false;
      const auto& x=a.expressions.nodes[i];const auto& y=b.expressions.nodes[i];
      if(x.kind!=y.kind||x.logical_leaf!=y.logical_leaf||x.children_begin!=y.children_begin||
         x.child_count!=y.child_count||x.members!=y.members||x.minimum_rank!=y.minimum_rank)return true;
    }
    for(size_t i=0;i<a.expressions.edges.size();++i){
      if(!work.take())return false;
      if(a.expressions.edges[i]!=b.expressions.edges[i])return true;
    }
    bool matches{};
    if(!same_range_values(a,a.primary,b,b.primary,work,matches)||!matches)return err.code==errc::none;
    for(size_t i=0;i<a.protected_members.size();++i){
      if(!same_range_values(a,a.protected_members[i],b,b.protected_members[i],work,matches)||!matches)return err.code==errc::none;
    }
    for(size_t p=0;p<a.ports.size();++p){
      if(!work.take())return false;
      const auto& x=a.ports[p];const auto& y=b.ports[p];
      if(x.role!=y.role||x.parent!=y.parent||x.depth!=y.depth||x.preorder!=y.preorder||x.expression_root!=y.expression_root||
         x.partitions.first!=y.partitions.first||x.partitions.count!=y.partitions.count)return true;
      if(!same_range_values(a,x.members,b,y.members,work,matches)||!matches)return err.code==errc::none;
    }
    for(size_t p=0;p<a.partitions.size();++p)for(unsigned side=0;side<2;++side){
      const auto& x=a.partitions[p];const auto& y=b.partitions[p];
      if(x.contexts[side].first!=y.contexts[side].first||x.contexts[side].count!=y.contexts[side].count)return true;
      if(!same_range_values(a,x.members[side],b,y.members[side],work,matches)||!matches)return err.code==errc::none;
    }
    for(size_t c=0;c<a.contexts.size();++c){
      if(!work.take())return false;
      const auto& x=a.contexts[c];const auto& y=b.contexts[c];
      if(x.first_origin!=y.first_origin||x.origin_preorder!=y.origin_preorder)return true;
      if(!same_annotations(a,x.nodes,b,y.nodes,work,matches)||!matches)return err.code==errc::none;
    }
    for(size_t i=0;i<a.outside.size();++i){if(!work.take())return false;
      const auto& x=a.outside[i];const auto& y=b.outside[i];
      if(x.kind!=y.kind||x.value!=y.value||x.left!=y.left||x.right!=y.right)return true;
    }
    same=true;return work.take(0);
  }();
  report.comparison_work=report.work;observe(a,report);report.completed=done;return done;
}

bool capture(const rs_conditional_chart_detail::builder_view& input,const rs_fold& carrier,
    uint64_t primary_cut,ogi::span<const uint64_t> protected_cuts,values& out,
    memory_budget& query,rs_context_limits limits,metrics& report,error& err) noexcept {
  namespace c=rs_conditional_chart_detail;
  report={};const auto before=out.memory.tracked_copy_bytes();out.clear();meter work{limits,report.work,report.cancelled,err};
  const bool done=[&]() noexcept {
    if(!work.take())return false;
    if(!input.model||!input.ordered||!input.source_count||input.source_count>65||input.config.donors>64||
       input.config.donors+1!=input.source_count||!input.ordered[0]||!carrier.shares_backing(*input.ordered[0]))
      return fail(err,errc::invalid_graph,0,"local contributor capture needs the exact live conditional carrier");
    if(&query==&out.memory||c::uses_budget(*input.model,&query))
      return fail(err,errc::invalid_graph,0,"local contributor capture query aliases retained storage");
    out.band=input.config.band;out.limits=input.config.limits;out.limits.kernel.cancellation={};out.revision=input.config.number;
    out.legacy_origins=c::legacy_origins(*input.model);out.leaves=carrier.observations().leaf_count();
    out.sites=carrier.observations().site_count();out.classes=carrier.observations().class_count();
    if(input.expressions){
      if(!copy_buffer(out.expressions.nodes,input.expressions->nodes,out.memory,work)||
         !copy_buffer(out.expressions.edges,input.expressions->edges,out.memory,work))return false;
    }
    if(!collect_members(carrier,primary_cut,out,out.primary,work))return false;
    for(const auto cut:protected_cuts){range members{};
      if(!collect_members(carrier,cut,out,members,work)||!append(out.protected_members,members,out.memory,work))return false;}
    const auto ports=c::port_count(*input.model);
    for(uint64_t p=0;p<ports;++p){
      if(!work.take())return false;
      rs_conditional_port_metrics row{};if(!c::port(*input.model,p,row,err))return false;
      port owned{};owned.parent=row.parent;owned.depth=row.depth;owned.role=row.role;
      if(!c::plan_order(*input.model,p,owned.preorder,err))return false;
      owned.family_revision=row.family_revision;owned.compiled_revision=row.compiled_revision;
      if(!c::port_expression_root(*input.model,p,owned.expression_root,err))return false;
      if(!collect_members(carrier,row.carrier_cut,out,owned.members,work))return false;
      owned.partitions={uint64_t(out.partitions.size()),row.partitions};
      for(uint64_t q=0;q<row.partitions;++q){
        if(!work.take())return false;
        rs_conditional_partition_metrics part{};if(!c::partition_geometry(*input.model,p,q,part,err))return false;
        partition owned_part{};
        for(unsigned side=0;side<2;++side){
          owned_part.members[side]={uint64_t(out.members.size()),part.slot_leaves[side]};
          for(uint64_t i=0;i<part.slot_leaves[side];++i){uint64_t rank{};
            // The legacy ordinal accessor restarts its exact clade traversal.
            // Charge its literal ordinal+1 visits until the owned-array adapter
            // replaces this source dependency in the integration phase.
            if(i==none||!work.take(i+1)||!c::partition_member_geometry(*input.model,p,q,side,i,rank,err)||
               !append(out.members,rank,out.memory,work))return false;
          }
          owned_part.contexts[side]={uint64_t(out.contexts.size()),part.slot_contexts[side]};
          for(uint64_t at=0;at<part.slot_contexts[side];++at){
            if(!work.take())return false;
            rs_conditional_context_metrics observed{};if(!c::context_geometry(*input.model,p,q,side,at,observed,err))return false;
            context owned_context{};owned_context.nodes={uint64_t(out.nodes.size()),observed.nodes};
            owned_context.first_origin=observed.first_source;owned_context.origin_preorder=observed.source_preorder;
            for(uint64_t n=0;n<observed.nodes;++n){rs_conditional_annotation node{};
              if(!work.take()||!c::context_node(*input.model,p,q,side,at,n,node,err)||!append(out.nodes,node,out.memory,work))return false;}
            if(!append(out.contexts,owned_context,out.memory,work))return false;
          }
        }
        if(!append(out.partitions,owned_part,out.memory,work))return false;
      }
      if(!append(out.ports,owned,out.memory,work))return false;
    }
    const auto outside=c::outside_nodes(*input.model);
    for(uint64_t n=0;n<outside;++n){rs_conditional_annotation node{};
      if(!work.take()||!c::outside_node(*input.model,n,node,err)||!append(out.outside,node,out.memory,work))return false;}
    auto remaining=limits;remaining.work.max_work-=report.work;metrics checked{};
    const bool valid=validate(out,query,remaining,checked,err);
    if(!add(report.work,checked.work,err))return false;
    report.cancelled=report.cancelled||checked.cancelled;report.references=checked.references;return valid&&work.take(0);
  }();
  observe(out,report);report.copy_bytes=out.memory.tracked_copy_bytes()-before;report.completed=done;return done;
}

bool endpoint::assign(ogi::span<const uint64_t> key,ogi::span<const uint64_t> ranks,
    uint64_t total,uint64_t ua,rs_context_limits limits,uint64_t& count,bool& cancelled,error& err) noexcept {
  meter work{limits,count,cancelled,err};
  if(words.size()||members.size()||key.empty()||ranks.empty()||!key.data||!ranks.data||ua>total)
    return fail(err,errc::invalid_graph,0,"local contributor endpoint needs fresh nonempty owned values");
  for(size_t i=0;i<ranks.size();++i){if(!work.take())return false;
    if(ranks[i]==none||(i&&ranks[i-1]>=ranks[i]))return fail(err,errc::invalid_graph,i,"local endpoint members are not sorted unique ranks");
    if(!members.push(ranks[i],err))return false;
    memory.note_copy(sizeof(uint64_t));
  }
  uint64_t nodes{};if(!checked_mul(ranks.size(),2,nodes)||!nodes||key.size()%2||key.size()/2!=nodes-1)
    return fail(err,errc::invalid_graph,0,"local endpoint key dimensions are not binary");
  for(const auto word:key){if(!work.take()||!words.push(word,err))return false;memory.note_copy(sizeof(uint64_t));}
  contextual_total=total;contextual_ua=ua;return work.take(0);
}
} // namespace ogi_phylo::rs_local_contributor_detail
