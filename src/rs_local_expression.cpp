#include "rs_local_expression_internal.hpp"
#include "rs_local_contributor_internal.hpp"
#include "rs_induced_grammar_internal.hpp"
#include "rs_context_internal.hpp"
#include <ogi/external_id_index.hpp>
namespace ogi_phylo::rs_local_contributor_detail {
namespace {
constexpr uint64_t absent=__UINT64_MAX__;
using meter=rs_context_detail::meter;
bool finite(uint64_t n) noexcept {return n&&n!=absent;}
bool limits_valid(rs_induced_limits l) noexcept {return finite(l.max_nodes)&&finite(l.max_edges)&&finite(l.kernel.work.max_work);}
template<class T> bool append(buffer<T>& out,const T& v,memory_budget& memory,meter& work) noexcept {
 if(!work.take()||!out.push(v,work.err))return false;
 memory.note_copy(sizeof(T));return true;
}
void rollback(expression_bank& b,size_t n,size_t e) noexcept {
 while(b.nodes.size()>n)b.nodes.pop();
 while(b.edges.size()>e)b.edges.pop();
}
struct set_index {
 memory_budget& memory;storage_pool pool;leaf_set_store sets;buffer<leaf_set_handle> keys;
 explicit set_index(memory_budget& m) noexcept:memory{m},keys{m,true}{}
 bool build(const expression_bank&,uint64_t,meter&,expression_metrics&) noexcept;
};
}
void expression_bank::clear() noexcept {nodes=buffer<rs_induced_node>{memory,true};edges=buffer<uint64_t>{memory,true};}
uint64_t remap_expression(uint64_t root,uint64_t base) noexcept {
 uint64_t out{};return root==absent||base==absent||!checked_add(root,base,out)||out==absent?absent:out;
}
bool append_expressions(const expression_bank& source,expression_bank& out,rs_induced_limits limits,
 expression_metrics& report,uint64_t& base,error& err) noexcept {
 report={};base=absent;
 if(&source==&out||!limits_valid(limits))return fail(err,errc::invalid_graph,0,"expression append needs distinct banks and finite limits");
 const auto before=out.memory.tracked_copy_bytes();const auto n=out.nodes.size(),e=out.edges.size();
 meter work{limits.kernel,report.work,report.cancelled,err};
 const bool okay=[&]() noexcept {
  uint64_t nodes{},edges{};
  if(!checked_add(n,source.nodes.size(),nodes)||!checked_add(e,source.edges.size(),edges)||nodes>__SIZE_MAX__||edges>__SIZE_MAX__)
   return fail(err,errc::overflow,0,"expression append extent overflows");
  if(nodes>limits.max_nodes||edges>limits.max_edges)return fail(err,errc::resource_limit,nodes,"expression bank ceiling reached");
  if(!work.take()||!out.nodes.reserve(size_t(nodes),err)||!out.edges.reserve(size_t(edges),err))return false;
  for(const auto child:source.edges){
   if(child>=source.nodes.size())return fail(err,errc::invalid_graph,child,"expression append child is absent");
   const auto mapped=remap_expression(child,n);
   if(mapped==absent||!append(out.edges,mapped,out.memory,work))return false;
  }
  for(const auto& original:source.nodes){auto node=original;
   if(node.children_begin>source.edges.size()||node.child_count>source.edges.size()-node.children_begin||
      !checked_add(node.children_begin,e,node.children_begin))return fail(err,errc::invalid_graph,0,"expression append edge range is invalid");
   if(!append(out.nodes,node,out.memory,work))return false;
  }
  return work.take(0);
 }();
 report.copy_bytes=out.memory.tracked_copy_bytes()-before;
 if(!okay){rollback(out,n,e);return false;}
 base=n;report.nodes=source.nodes.size();report.edges=source.edges.size();report.completed=true;return true;
}
namespace {
bool set_index::build(const expression_bank& bank,uint64_t universe,meter& work,expression_metrics& report) noexcept {
 if(!finite(universe))return fail(work.err,errc::invalid_graph,universe,"expression universe is invalid");
 if(!work.take()||!pool.initialize(memory,storage_backend::chain,work.err)||
    !sets.initialize(memory,pool,work.err)||!keys.reserve(bank.nodes.size(),work.err))return false;
 for(const auto edge:bank.edges){if(!work.take())return false;
  if(edge>=bank.nodes.size())return fail(work.err,errc::invalid_graph,edge,"expression edge target is absent");}
 for(size_t id=0;id<bank.nodes.size();++id){
  if(!work.take())return false;
  const auto node=bank.nodes[id];leaf_set_handle key{};uint64_t minimum=absent;
  if(node.children_begin>bank.edges.size()||node.child_count>bank.edges.size()-node.children_begin)
   return fail(work.err,errc::invalid_graph,id,"expression edge span is invalid");
  const auto child=[&](uint64_t j,uint64_t& out) noexcept {
   out=bank.edges[size_t(node.children_begin+j)];
   return out<id||fail(work.err,errc::invalid_graph,id,"expression child is not before parent");};
  if(node.kind==rs_induced_node_kind::empty){
   if(node.child_count||node.logical_leaf!=absent)return fail(work.err,errc::invalid_graph,id,"expression epsilon is malformed");
  }else if(node.kind==rs_induced_node_kind::leaf){
   if(node.child_count||node.logical_leaf>=universe)return fail(work.err,errc::invalid_graph,id,"expression global leaf is invalid");
   if(!work.take()||!sets.singleton(node.logical_leaf,key,work.err))return false;
   ++report.set_operations;minimum=node.logical_leaf;
  }else if(node.kind==rs_induced_node_kind::product){
   uint64_t a{},b{};bool overlap{};
   if(node.logical_leaf!=absent||node.child_count!=2)return fail(work.err,errc::invalid_graph,id,"expression product is not binary");
   if(!child(0,a)||!child(1,b))return false;
   if(!keys[size_t(a)].count||!keys[size_t(b)].count||bank.nodes[size_t(a)].minimum_rank>=bank.nodes[size_t(b)].minimum_rank)
    return fail(work.err,errc::invalid_graph,id,"expression product is unary or noncanonical");
   if(!work.take()||!sets.unite(keys[size_t(a)],keys[size_t(b)],key,overlap,work.err))return false;
   ++report.set_operations;
   if(overlap)return fail(work.err,errc::invalid_graph,id,"expression product repeats exact members");
   minimum=bank.nodes[size_t(a)].minimum_rank;
  }else if(node.kind==rs_induced_node_kind::choice){
   uint64_t first{};
   if(node.logical_leaf!=absent||node.child_count<2)return fail(work.err,errc::invalid_graph,id,"expression choice is unary or empty");
   if(!child(0,first))return false;
   key=keys[size_t(first)];minimum=bank.nodes[size_t(first)].minimum_rank;
   if(!key.count)return fail(work.err,errc::invalid_graph,id,"expression epsilon choice was not suppressed");
   for(uint64_t j=1;j<node.child_count;++j){uint64_t next{};
    if(!work.take()||!child(j,next))return false;
    ++report.set_operations;
    if(!sets.exact_equal(key,keys[size_t(next)]))return fail(work.err,errc::invalid_graph,id,"expression choice changes exact members");}
  }else return fail(work.err,errc::invalid_graph,id,"expression kind is unknown");
  if(key.count!=node.members||minimum!=node.minimum_rank)return fail(work.err,errc::invalid_graph,id,"expression member metadata differs");
  if(!append(keys,key,memory,work))return false;
 }
 report.nodes=bank.nodes.size();report.edges=bank.edges.size();return work.take(0);
}
}
bool validate_expressions(const expression_bank& bank,uint64_t universe,memory_budget& scratch,
 rs_context_limits limits,expression_metrics& report,error& err) noexcept {
 report={};
 if(&scratch==&bank.memory||!finite(limits.work.max_work))return fail(err,errc::invalid_graph,0,"expression validation needs private finite scratch");
 const auto before=scratch.tracked_copy_bytes();meter work{limits,report.work,report.cancelled,err};
 set_index index{scratch};const bool okay=index.build(bank,universe,work,report);
 report.copy_bytes=scratch.tracked_copy_bytes()-before;report.completed=okay;return okay;
}
bool expression_members(const expression_bank& bank,uint64_t root,uint64_t universe,memory_budget& scratch,
 memory_budget& output,rs_context_limits limits,buffer<uint64_t>& out,expression_metrics& report,error& err) noexcept {
 report={};out.clear();
 if(root>=bank.nodes.size()||&scratch==&bank.memory||&output==&bank.memory||!finite(limits.work.max_work))
  return fail(err,errc::invalid_graph,root,"expression members need valid root and private providers");
 out=buffer<uint64_t>{output};
 const auto a=scratch.tracked_copy_bytes(),b=output.tracked_copy_bytes();meter work{limits,report.work,report.cancelled,err};
 const bool okay=[&]() noexcept {
  set_index index{scratch};if(!index.build(bank,universe,work,report))return false;
  const auto key=index.keys[size_t(root)];report.members=key.count;
  if(key.count>__SIZE_MAX__||!out.reserve(size_t(key.count),err))return false;
  auto cursor=index.sets.begin(key);uint64_t member{};
  for(uint64_t i=0;i<key.count;++i){
   if(!work.take()||!index.sets.next(cursor,member))return err.code!=errc::none?false:fail(err,errc::invalid_graph,root,"expression member extent differs");
   if(!append(out,member,output,work))return false;}
  if(index.sets.next(cursor,member))return fail(err,errc::invalid_graph,root,"expression member extent exceeds count");
  return work.take(0);
 }();
 report.copy_bytes=scratch.tracked_copy_bytes()-a;
 if(&scratch!=&output){const auto delta=output.tracked_copy_bytes()-b;
  report.copy_bytes=delta>absent-report.copy_bytes?absent:report.copy_bytes+delta;}
 report.completed=okay;if(!okay){out.clear();report.members=0;}return okay;
}
bool expression_clade_all(const expression_bank& bank,uint64_t root,uint64_t universe,
 const uint64_t* members,size_t count,memory_budget& scratch,rs_context_limits limits,
 expression_metrics& report,bool& all,error& err) noexcept {
 report={};all=false;
 if(root>=bank.nodes.size()||!count||!members||&scratch==&bank.memory||!finite(limits.work.max_work))
  return fail(err,errc::invalid_graph,root,"expression clade request is invalid");
 const auto before=scratch.tracked_copy_bytes();meter work{limits,report.work,report.cancelled,err};bool answer{};
 const bool okay=[&]() noexcept {
  set_index index{scratch};if(!index.build(bank,universe,work,report))return false;
  leaf_set_handle wanted{};
  for(size_t i=0;i<count;++i){leaf_set_handle singleton{},next{};bool overlap{};
   if(!work.take())return false;
   if(members[i]>=universe||(i&&members[i-1]>=members[i]))return fail(err,errc::invalid_graph,i,"expression clade ranks are not canonical");
   if(!index.sets.singleton(members[i],singleton,err)||!index.sets.unite(wanted,singleton,next,overlap,err))return false;
   report.set_operations+=2;wanted=next;
  }
  buffer<uint8_t> flags{scratch,true};if(!flags.reserve(bank.nodes.size(),err))return false;
  for(size_t id=0;id<bank.nodes.size();++id){
   if(!work.take())return false;
   const auto node=bank.nodes[id];bool has=index.sets.exact_equal(index.keys[id],wanted);++report.set_operations;
   if(!has&&node.kind==rs_induced_node_kind::product)
    has=flags[size_t(bank.edges[size_t(node.children_begin)])]||flags[size_t(bank.edges[size_t(node.children_begin+1)])];
   else if(!has&&node.kind==rs_induced_node_kind::choice){
    has=true;
    for(uint64_t j=0;j<node.child_count;++j){if(!work.take())return false;
     if(!flags[size_t(bank.edges[size_t(node.children_begin+j)])])has=false;}
   }
   if(!append(flags,uint8_t(has),scratch,work))return false;
  }
  answer=flags[size_t(root)];report.members=count;return work.take(0);
 }();
 report.copy_bytes=scratch.tracked_copy_bytes()-before;report.completed=okay;if(okay)all=answer;return okay;
}
bool append_induced_expression(const rs_induced_grammar& source,const rs_fold& ambient,expression_bank& out,
 memory_budget& scratch,rs_induced_limits limits,expression_metrics& report,uint64_t& root,error& err) noexcept {
 report={};root=absent;
 const auto* observations=rs_induced_search_detail::access::observations(source);
 const auto* owner=rs_induced_search_detail::access::owner(source);
 if(!observations||!ambient.usable()||!limits_valid(limits)||&scratch==&out.memory||owner==&out.memory||owner==&scratch)
  return fail(err,errc::invalid_graph,0,"induced expression import needs private ready owners");
 const rs_fold* sources[]{observations};const memory_budget* roles[]{&out.memory,&scratch};
 if(!rs_conditional_chart_detail::io_sources(ambient,sources,1,roles,2,err))return false;
 const auto a=out.memory.tracked_copy_bytes(),b=scratch.tracked_copy_bytes();
 const auto n=out.nodes.size(),e=out.edges.size();meter work{limits.kernel,report.work,report.cancelled,err};
 const bool okay=[&]() noexcept {
  if(!work.take(0))return false;
  report.classes=ambient.observations().class_count();
  if(report.classes>limits.kernel.max_classes)return fail(err,errc::resource_limit,report.classes,"expression import class ceiling reached");
  rs_compat_metrics compatible{};const auto same=ambient.compatible_with(*observations,scratch,
   {limits.kernel.work.max_work-report.work},compatible,err);
  if(compatible.work>limits.kernel.work.max_work-report.work)return fail(err,errc::overflow,0,"expression compatibility WORK exceeds cap");
  report.compatibility_work=compatible.work;report.work+=compatible.work;
  if(!same||!work.take(0))return false;
  if(!compatible.compatible)return fail(err,errc::unsupported,0,"expression import observations differ");
  uint64_t nodes{},edges{};
  if(!checked_add(n,source.node_count(),nodes)||!checked_add(e,source.edge_count(),edges)||nodes>__SIZE_MAX__||edges>__SIZE_MAX__)
   return fail(err,errc::overflow,0,"induced expression extent overflows");
  if(nodes>limits.max_nodes||edges>limits.max_edges)return fail(err,errc::resource_limit,nodes,"induced expression bank ceiling reached");
  if(!work.take()||!out.nodes.reserve(size_t(nodes),err)||!out.edges.reserve(size_t(edges),err))return false;
  for(uint64_t i=0;i<source.edge_count();++i){const auto id=source.child(i);
   if(id>=source.node_count())return fail(err,errc::invalid_graph,id,"induced expression child is absent");
   if(!append(out.edges,remap_expression(id,n),out.memory,work))return false;}
  for(uint64_t i=0;i<source.node_count();++i){const auto* original=source.node(i);
   if(!original)return fail(err,errc::invalid_graph,i,"induced expression node is absent");
   auto node=*original;
   if(!checked_add(node.children_begin,e,node.children_begin))return fail(err,errc::overflow,i,"induced expression edge base overflows");
   if(!append(out.nodes,node,out.memory,work))return false;}
  if(source.root()>=source.node_count())return fail(err,errc::invalid_graph,0,"induced expression root is absent");
  return work.take(0);
 }();
 const auto x=out.memory.tracked_copy_bytes()-a,y=scratch.tracked_copy_bytes()-b;
 report.copy_bytes=y>absent-x?absent:x+y;
 if(!okay){rollback(out,n,e);return false;}
 root=remap_expression(source.root(),n);report.nodes=source.node_count();report.edges=source.edge_count();
 report.members=source.member_count();report.completed=true;return true;
}
bool append_expression_choice(expression_bank& bank,const uint64_t* roots,size_t count,memory_budget& scratch,
 rs_induced_limits limits,expression_metrics& report,uint64_t& root,error& err) noexcept {
 report={};root=absent;
 if(!count||!roots||&scratch==&bank.memory||!limits_valid(limits))return fail(err,errc::invalid_graph,0,"expression choice needs roots and private finite scratch");
 const auto n=bank.nodes.size(),e=bank.edges.size();const auto a=bank.memory.tracked_copy_bytes(),b=scratch.tracked_copy_bytes();
 meter work{limits.kernel,report.work,report.cancelled,err};uint64_t result=absent;
 const bool okay=[&]() noexcept {
  uint64_t universe=1;
  for(const auto& node:bank.nodes){if(!work.take())return false;
   if(node.kind==rs_induced_node_kind::leaf&&node.logical_leaf>=universe){
    if(!checked_add(node.logical_leaf,1,universe)||universe==absent)return fail(err,errc::overflow,0,"expression choice universe overflows");}}
  set_index index{scratch};if(!index.build(bank,universe,work,report))return false;
  buffer<uint64_t> options{scratch,true};
  for(size_t i=0;i<count;++i){if(roots[i]>=n)return fail(err,errc::invalid_graph,i,"expression choice root is absent");
   if(!append(options,roots[i],scratch,work))return false;}
  const auto key=index.keys[size_t(options[0])];
  for(const auto id:options){if(!work.take())return false;++report.set_operations;
   if(!index.sets.exact_equal(key,index.keys[size_t(id)]))return fail(err,errc::invalid_graph,id,"expression union changes exact members");}
  if(count==1||!key.count){result=options[0];return work.take(0);}
  if(n>=limits.max_nodes||e>limits.max_edges||count>limits.max_edges-e)
   return fail(err,errc::resource_limit,n,"expression union bank ceiling reached");
  rs_induced_node node{};node.kind=rs_induced_node_kind::choice;node.children_begin=e;node.child_count=count;
  node.members=key.count;node.minimum_rank=bank.nodes[size_t(options[0])].minimum_rank;
  for(const auto id:options)if(!append(bank.edges,id,bank.memory,work))return false;
  if(!append(bank.nodes,node,bank.memory,work)||!work.take(0))return false;
  result=n;return true;
 }();
 const auto x=bank.memory.tracked_copy_bytes()-a,y=scratch.tracked_copy_bytes()-b;report.copy_bytes=y>absent-x?absent:x+y;
 if(!okay){rollback(bank,n,e);return false;}
 root=result;report.nodes=bank.nodes.size()-n;report.edges=bank.edges.size()-e;report.completed=true;return true;
}
namespace {
struct value_builder {
 const values& source;expression_bank& out;memory_budget& scratch;rs_induced_limits limits;meter& work;
 buffer<uint64_t> owned_ports;buffer<uint64_t>& ports;uint64_t expression_base{};
 value_builder(const values& v,expression_bank& b,memory_budget& q,rs_induced_limits l,meter& w,uint64_t base,
     buffer<uint64_t>* memo=nullptr) noexcept
  :source{v},out{b},scratch{q},limits{l},work{w},owned_ports{q,true},ports{memo?*memo:owned_ports},expression_base{base}{}
 bool make(rs_induced_node node,const uint64_t* children,size_t count,uint64_t& root) noexcept {
  if(out.nodes.size()>=limits.max_nodes||out.edges.size()>limits.max_edges||count>limits.max_edges-out.edges.size())
   return fail(work.err,errc::resource_limit,out.nodes.size(),"value expression bank ceiling reached");
  node.children_begin=out.edges.size();node.child_count=count;root=out.nodes.size();
  for(size_t i=0;i<count;++i){if(children[i]>=root)return fail(work.err,errc::invalid_graph,root,"value expression child order is invalid");
   if(!append(out.edges,children[i],out.memory,work))return false;}
  return append(out.nodes,node,out.memory,work);
 }
 bool product(uint64_t a,uint64_t b,uint64_t& root) noexcept {
  if(!work.take()||a>=out.nodes.size()||b>=out.nodes.size())return work.err.code!=errc::none?false:fail(work.err,errc::invalid_graph,0,"value product root is absent");
  const auto x=out.nodes[size_t(a)],y=out.nodes[size_t(b)];
  if(!x.members||!y.members){root=x.members?a:b;return true;}
  rs_induced_node node{};node.kind=rs_induced_node_kind::product;
  if(!checked_add(x.members,y.members,node.members))return fail(work.err,errc::overflow,0,"value product member count overflows");
  node.minimum_rank=x.minimum_rank<y.minimum_rank?x.minimum_rank:y.minimum_rank;
  uint64_t children[]{a,b};if(x.minimum_rank>y.minimum_rank){children[0]=b;children[1]=a;}
  return make(node,children,2,root);
 }
 bool choice(const buffer<uint64_t>& choices,uint64_t& root) noexcept {
  if(!work.take()||choices.empty())return work.err.code!=errc::none?false:fail(work.err,errc::invalid_graph,0,"value expression choice is empty");
  if(choices[0]>=out.nodes.size())return fail(work.err,errc::invalid_graph,0,"value expression choice root is absent");
  const auto first=out.nodes[size_t(choices[0])];
  for(const auto id:choices){if(!work.take())return false;
   if(id>=out.nodes.size()||out.nodes[size_t(id)].members!=first.members||out.nodes[size_t(id)].minimum_rank!=first.minimum_rank)
    return fail(work.err,errc::invalid_graph,id,"value expression choice geometry differs");}
  if(choices.size()==1||!first.members){root=choices[0];return true;}
  rs_induced_node node{};node.kind=rs_induced_node_kind::choice;node.members=first.members;node.minimum_rank=first.minimum_rank;
  return make(node,choices.data(),choices.size(),root);
 }
 bool annotations(range,uint64_t&) noexcept;
 bool annotations(ogi::span<const rs_conditional_annotation>,uint64_t&) noexcept;
 bool compile(uint64_t,uint64_t&) noexcept;
};
bool value_builder::annotations(range input,uint64_t& root) noexcept {
 if(!valid_range(input,source.nodes.size())||!input.count)return fail(work.err,errc::invalid_graph,0,"value expression annotation range is invalid");
 return annotations({source.nodes.data()+size_t(input.first),size_t(input.count)},root);
}
bool value_builder::annotations(ogi::span<const rs_conditional_annotation> input,uint64_t& root) noexcept {
 if(input.empty()||!input.data)return fail(work.err,errc::invalid_graph,0,"value expression context is empty");
 buffer<uint64_t> ids{scratch,true};
 for(size_t i=0;i<input.size();++i){if(!work.take())return false;
  const auto n=input[i];uint64_t id{};
  if(n.kind==rs_conditional_annotation_kind::logical_leaf){
   if(n.value>=source.leaves)return fail(work.err,errc::invalid_graph,n.value,"value expression global leaf is invalid");
   rs_induced_node node{};node.kind=rs_induced_node_kind::leaf;node.logical_leaf=node.minimum_rank=n.value;node.members=1;
   if(!make(node,nullptr,0,id))return false;
  }else if(n.kind==rs_conditional_annotation_kind::binary){
   if(n.left>=i||n.right>=i)return fail(work.err,errc::invalid_graph,i,"value expression annotation dependency is invalid");
   if(!product(ids[size_t(n.left)],ids[size_t(n.right)],id))return false;
  }else if(n.kind==rs_conditional_annotation_kind::selected_reference){
   if(n.value>=ports.size()||ports[size_t(n.value)]==absent)return fail(work.err,errc::invalid_graph,n.value,"value expression selected descendant is unavailable");
   id=ports[size_t(n.value)];
  }else if(n.kind==rs_conditional_annotation_kind::rich_reference){
   id=remap_expression(n.value,expression_base);
   if(n.value>=source.expressions.nodes.size()||id>=out.nodes.size())return fail(work.err,errc::invalid_graph,n.value,"value expression imported root is unavailable");
  }else return fail(work.err,errc::invalid_graph,i,"value expression annotation kind is unknown");
  if(!append(ids,id,scratch,work))return false;
 }
 root=ids[ids.size()-1];return true;
}
bool value_builder::compile(uint64_t requested,uint64_t& root) noexcept {
 if(requested>=source.ports.size())return fail(work.err,errc::invalid_graph,requested,"value expression port is unavailable");
 if(ports.empty()){
  if(!ports.resize(source.ports.size(),work.err))return false;
  for(auto& id:ports){if(!work.take())return false;id=absent;scratch.note_copy(sizeof(uint64_t));}
 }
 if(ports.size()!=source.ports.size())return fail(work.err,errc::invalid_graph,requested,"value expression lexical memo dimensions differ");
 if(ports[size_t(requested)]!=absent){
  root=ports[size_t(requested)];
  if(root>=out.nodes.size())return fail(work.err,errc::invalid_graph,root,"value expression lexical memo root is absent");
  return work.take(0);
 }
 for(size_t p=source.ports.size();p-- >0;){if(!work.take())return false;
  if(ports[p]!=absent)continue;
  uint64_t ancestor=p;size_t steps{};
  while(ancestor!=absent&&ancestor!=requested){
   if(!work.take())return false;
   if(ancestor>=source.ports.size()||++steps>source.ports.size())
    return fail(work.err,errc::invalid_graph,p,"value expression parent chain is invalid");
   ancestor=source.ports[size_t(ancestor)].parent;
  }
  if(ancestor!=requested)continue;
  const auto& port=source.ports[p];buffer<uint64_t> rows{scratch,true};
  if(!valid_range(port.partitions,source.partitions.size()))return fail(work.err,errc::invalid_graph,p,"value expression partition span is invalid");
  for(uint64_t q=0;q<port.partitions.count;++q){const auto part=source.partitions[size_t(port.partitions.first+q)];uint64_t sides[2]{};
   for(unsigned side=0;side<2;++side){buffer<uint64_t> choices{scratch,true};
    if(!valid_range(part.contexts[side],source.contexts.size()))return fail(work.err,errc::invalid_graph,p,"value expression context span is invalid");
    for(uint64_t c=0;c<part.contexts[side].count;++c){uint64_t child{};
     if(!annotations(source.contexts[size_t(part.contexts[side].first+c)].nodes,child)||!append(choices,child,scratch,work))return false;}
    if(!choice(choices,sides[side]))return false;
   }
   uint64_t row{};if(!product(sides[0],sides[1],row)||!append(rows,row,scratch,work))return false;
  }
  if(port.expression_root!=absent){const auto imported=remap_expression(port.expression_root,expression_base);
   if(port.expression_root>=source.expressions.nodes.size()||imported>=out.nodes.size())return fail(work.err,errc::invalid_graph,p,"value family imported root is unavailable");
   if(!append(rows,imported,scratch,work))return false;}
  if(!choice(rows,ports[p]))return false;
 }
 root=ports[size_t(requested)];return work.take(0);
}
}
bool append_value_expression(const values& source,uint64_t port,expression_bank& out,memory_budget& scratch,
 rs_induced_limits limits,expression_metrics& report,uint64_t& root,error& err,uint64_t base) noexcept {
 report={};root=absent;
 if(port>=source.ports.size()||&scratch==&out.memory||&scratch==&source.memory||!limits_valid(limits))
  return fail(err,errc::invalid_graph,port,"value expression freeze needs private finite owners");
 const auto n=out.nodes.size(),e=out.edges.size(),a=out.memory.tracked_copy_bytes(),b=scratch.tracked_copy_bytes();
 meter work{limits.kernel,report.work,report.cancelled,err};uint64_t result=absent;
 const bool okay=[&]() noexcept {
  if(!work.take(0))return false;
  if(base==absent){auto remaining=limits;remaining.kernel.work.max_work-=report.work;expression_metrics copied{};
   const bool added=append_expressions(source.expressions,out,remaining,copied,base,err);
   if(copied.work>limits.kernel.work.max_work-report.work)return fail(err,errc::overflow,0,"value expression copy WORK exceeds cap");
   report.work+=copied.work;report.cancelled|=copied.cancelled;if(!added)return false;
  }
  if(base>out.nodes.size()||source.expressions.nodes.size()>out.nodes.size()-base)
   return fail(err,errc::invalid_graph,base,"value expression source bank base is invalid");
  value_builder builder{source,out,scratch,limits,work,base};
  if(!builder.compile(port,result))return false;
  if(result>=out.nodes.size()||out.nodes[size_t(result)].members!=source.ports[size_t(port)].members.count)
   return fail(err,errc::invalid_graph,port,"frozen value expression member count differs");
  return work.take(0);
 }();
 const auto x=out.memory.tracked_copy_bytes()-a,y=scratch.tracked_copy_bytes()-b;report.copy_bytes=y>absent-x?absent:x+y;
 if(!okay){rollback(out,n,e);return false;}
 root=result;report.nodes=out.nodes.size()-n;report.edges=out.edges.size()-e;report.members=out.nodes[size_t(root)].members;
 report.completed=true;return true;
}
bool append_context_expression(const values& source,ogi::span<const rs_conditional_annotation> input,
 expression_bank& out,memory_budget& scratch,rs_induced_limits limits,expression_metrics& report,
 uint64_t& root,error& err,uint64_t base,buffer<uint64_t>* compiled_ports) noexcept {
 report={};root=absent;
 if(input.empty()||!input.data||&scratch==&out.memory||&scratch==&source.memory||!limits_valid(limits)){
  if(compiled_ports)compiled_ports->clear();
  return fail(err,errc::invalid_graph,0,"context expression freeze needs complete input and private finite owners");
 }
 if(out.nodes.size()>limits.max_nodes||out.edges.size()>limits.max_edges){
  if(compiled_ports)compiled_ports->clear();
  return fail(err,errc::resource_limit,out.nodes.size(),"context expression bank exceeds held total ceiling");
 }
 const auto n=out.nodes.size(),e=out.edges.size(),a=out.memory.tracked_copy_bytes(),b=scratch.tracked_copy_bytes();
 meter work{limits.kernel,report.work,report.cancelled,err};uint64_t result=absent;
 const bool okay=[&]() noexcept {
  if(!work.take(0))return false;
  if(base==absent){auto remaining=limits;remaining.kernel.work.max_work-=report.work;expression_metrics copied{};
   const bool added=append_expressions(source.expressions,out,remaining,copied,base,err);
   if(copied.work>limits.kernel.work.max_work-report.work)return fail(err,errc::overflow,0,"context expression copy WORK exceeds cap");
   report.work+=copied.work;report.cancelled|=copied.cancelled;if(!added)return false;
  }
  if(base>out.nodes.size()||source.expressions.nodes.size()>out.nodes.size()-base)
   return fail(err,errc::invalid_graph,base,"context expression source bank base is invalid");
  value_builder builder{source,out,scratch,limits,work,base,compiled_ports};
  for(const auto& node:input){
   if(!work.take())return false;
   if(node.kind==rs_conditional_annotation_kind::selected_reference){uint64_t child{};
    if(!builder.compile(node.value,child))return false;}
  }
  return builder.annotations(input,result)&&work.take(0);
 }();
 const auto x=out.memory.tracked_copy_bytes()-a,y=scratch.tracked_copy_bytes()-b;report.copy_bytes=y>absent-x?absent:x+y;
 if(!okay){rollback(out,n,e);if(compiled_ports)compiled_ports->clear();return false;}
 root=result;report.nodes=out.nodes.size()-n;report.edges=out.edges.size()-e;report.members=out.nodes[size_t(root)].members;
 report.completed=true;return true;
}

namespace {
struct node_pair {uint64_t a{},b{};};
uint64_t mix(uint64_t x) noexcept {x=(x^(x>>30))*uint64_t{0xbf58476d1ce4e5b9ULL};x=(x^(x>>27))*uint64_t{0x94d049bb133111ebULL};return x^(x>>31);}
uint64_t pair_hash(node_pair p) noexcept {return mix(p.a)^((mix(p.b)<<1)|(mix(p.b)>>63));}
struct pair_index {
 memory_budget& memory;meter& work;buffer<node_pair> pairs;buffer<uint64_t> slots;
 pair_index(memory_budget& m,meter& w) noexcept:memory{m},work{w},pairs{m,true},slots{m,true}{}
 bool enter(node_pair p,bool& fresh) noexcept {
  fresh=false;
  if(pairs.size()>=slots.size()/2){
   if(slots.size()>__SIZE_MAX__/2)return fail(work.err,errc::overflow,0,"expression equality index overflows");
   buffer<uint64_t> next{memory,true};const auto capacity=slots.empty()?size_t{16}:slots.size()*2;
   if(!next.resize(capacity,work.err))return false;
   for(size_t i=0;i<pairs.size();++i){
    const auto position=ogi::probe_external_ids({next.data(),next.size()},pair_hash(pairs[i]),
     {&work,[](void* c,uint64_t) noexcept {return static_cast<meter*>(c)->take()?ogi::external_id_index_action::next:ogi::external_id_index_action::reject;}});
    if(!position)return work.err.code!=errc::none?false:fail(work.err,errc::invalid_graph,0,"expression equality reindex failed");
    next[position->slot]=i+1;memory.note_copy(sizeof(uint64_t));
   }
   slots=static_cast<buffer<uint64_t>&&>(next);
  }
  struct lookup {pair_index& index;node_pair wanted;} request{*this,p};
  const auto position=ogi::probe_external_ids({slots.data(),slots.size()},pair_hash(p),
   {&request,[](void* c,uint64_t id) noexcept {
    auto& r=*static_cast<lookup*>(c);if(!r.index.work.take())return ogi::external_id_index_action::reject;
    if(id){const auto q=r.index.pairs[size_t(id-1)];if(q.a==r.wanted.a&&q.b==r.wanted.b)return ogi::external_id_index_action::match;}
    return ogi::external_id_index_action::next;
   }});
  if(!position)return work.err.code!=errc::none?false:fail(work.err,errc::invalid_graph,0,"expression equality lookup failed");
  if(position->id)return true;
  if(!append(pairs,p,memory,work))return false;
  slots[position->slot]=pairs.size();memory.note_copy(sizeof(uint64_t));fresh=true;return true;
 }
};
}
bool expression_equal(const expression_bank& a,uint64_t root_a,const expression_bank& b,uint64_t root_b,
 memory_budget& scratch,rs_context_limits limits,expression_metrics& report,bool& equal,error& err) noexcept {
 report={};equal=false;
 if(&scratch==&a.memory||&scratch==&b.memory||!finite(limits.work.max_work))return fail(err,errc::invalid_graph,0,"expression equality needs private finite scratch");
 const auto before=scratch.tracked_copy_bytes();meter work{limits,report.work,report.cancelled,err};bool answer=true;
 const bool okay=[&]() noexcept {
  if(!work.take())return false;
  if(root_a==absent||root_b==absent){answer=root_a==root_b;return true;}
  if(root_a>=a.nodes.size()||root_b>=b.nodes.size())return fail(err,errc::invalid_graph,0,"expression equality root is absent");
  if(&a==&b&&root_a==root_b)return true;
  pair_index seen{scratch,work};buffer<node_pair> pending{scratch,true};
  if(!append(pending,node_pair{root_a,root_b},scratch,work))return false;
  while(!pending.empty()){
   if(!work.take())return false;
   const auto p=pending[pending.size()-1];pending.pop();bool fresh{};
   if(p.a>=a.nodes.size()||p.b>=b.nodes.size())return fail(err,errc::invalid_graph,0,"expression equality child is absent");
   if(!seen.enter(p,fresh))return false;
   if(!fresh)continue;
   const auto x=a.nodes[size_t(p.a)],y=b.nodes[size_t(p.b)];++report.nodes;
   if(uint64_t(x.kind)>uint64_t(rs_induced_node_kind::choice)||uint64_t(y.kind)>uint64_t(rs_induced_node_kind::choice))return fail(err,errc::invalid_graph,0,"expression equality kind is unknown");
   if(x.kind!=y.kind||x.logical_leaf!=y.logical_leaf||x.child_count!=y.child_count||x.members!=y.members||x.minimum_rank!=y.minimum_rank){answer=false;return true;}
   if(x.children_begin>a.edges.size()||x.child_count>a.edges.size()-x.children_begin||
      y.children_begin>b.edges.size()||y.child_count>b.edges.size()-y.children_begin)
    return fail(err,errc::invalid_graph,0,"expression equality edge span is invalid");
   for(uint64_t j=0;j<x.child_count;++j){const auto ca=a.edges[size_t(x.children_begin+j)],cb=b.edges[size_t(y.children_begin+j)];
    if(ca>=p.a||cb>=p.b)return fail(err,errc::invalid_graph,0,"expression equality edge is not postorder");
    if(!append(pending,node_pair{ca,cb},scratch,work))return false;
    ++report.edges;}
  }
  return work.take(0);
 }();
 report.copy_bytes=scratch.tracked_copy_bytes()-before;report.completed=okay;if(okay)equal=answer;return okay;
}
bool expression_payload(codec io,expression_bank& value,uint64_t universe,memory_budget& scratch,
 rs_induced_limits limits,expression_metrics& report,error& err) noexcept {
 report={};
 if(!io.number||(io.reading&&!io.remaining)||&scratch==&value.memory||!limits_valid(limits)||
    (io.reading&&(!value.nodes.empty()||!value.edges.empty())))
  return fail(err,errc::invalid_graph,0,"expression codec needs private finite empty reader");
 const auto a=value.memory.tracked_copy_bytes(),b=scratch.tracked_copy_bytes();meter work{limits.kernel,report.work,report.cancelled,err};
 expression_bank staged{value.memory};auto& bank=io.reading?staged:value;
 const auto number=[&](uint64_t& n) noexcept {auto encoded=n;
  if(!work.take()||!io.number(io.context,encoded))return err.code!=errc::none?false:fail(err,io.reading?errc::malformed:errc::io,0,"expression transport failed");
  if(io.reading)n=encoded;
  return true;
 };
 const bool okay=[&]() noexcept {
  if(!work.take(0))return false;
  if(!io.reading){set_index index{scratch};if(!index.build(bank,universe,work,report))return false;}
  uint64_t version=1,nodes=bank.nodes.size(),edges=bank.edges.size(),words{},bytes{};
  if(!number(version)||!number(nodes)||!number(edges))return false;
  if(version!=1)return fail(err,errc::malformed,version,"expression payload version is unsupported");
  if(nodes>limits.max_nodes||edges>limits.max_edges||nodes>__SIZE_MAX__||edges>__SIZE_MAX__)
   return fail(err,errc::resource_limit,nodes,"expression payload extent exceeds ceiling");
  if(!checked_mul(nodes,6,words)||!checked_add(words,edges,words)||!checked_mul(words,sizeof(uint64_t),bytes))
   return fail(err,errc::overflow,0,"expression payload byte extent overflows");
  if(io.reading){
   if(bytes>io.remaining(io.context))return fail(err,errc::malformed,0,"expression payload is truncated");
   uint64_t node_bytes{},edge_bytes{},typed_charge{};
   // memory_budget charges a16-byte (two u64) header per nonempty allocation.
   // Admit both typed banks together, including all already-live owner bytes,
   // before either reserve can allocate a partial decoded bank.
   if(!checked_mul(nodes,sizeof(rs_induced_node),node_bytes)||!checked_mul(edges,sizeof(uint64_t),edge_bytes)||
      node_bytes>__SIZE_MAX__||edge_bytes>__SIZE_MAX__||!checked_add(node_bytes,edge_bytes,typed_charge)||
      (nodes&&!checked_add(typed_charge,2*sizeof(uint64_t),typed_charge))||
      (edges&&!checked_add(typed_charge,2*sizeof(uint64_t),typed_charge)))
    return fail(err,errc::overflow,0,"expression typed allocation extent overflows");
   if(value.memory.current()>value.memory.limit()||typed_charge>value.memory.limit()-value.memory.current())
    return fail(err,errc::resource_limit,0,"expression typed banks exceed coexistence budget");
   if(!bank.nodes.reserve(size_t(nodes),err)||!bank.edges.reserve(size_t(edges),err))return false;
  }
  for(uint64_t id=0;id<nodes;++id){auto node=io.reading?rs_induced_node{}:bank.nodes[size_t(id)];auto kind=uint64_t(node.kind);
   if(!number(kind)||!number(node.logical_leaf)||!number(node.children_begin)||!number(node.child_count)||
      !number(node.members)||!number(node.minimum_rank))return false;
   if(kind>uint64_t(rs_induced_node_kind::choice))return fail(err,errc::malformed,id,"expression payload kind is invalid");
   if(io.reading){node.kind=rs_induced_node_kind(kind);if(!append(bank.nodes,node,bank.memory,work))return false;}
  }
  for(uint64_t id=0;id<edges;++id){uint64_t child=io.reading?0:bank.edges[size_t(id)];
   if(!number(child)||(io.reading&&!append(bank.edges,child,bank.memory,work)))return false;}
  if(io.reading){set_index index{scratch};if(!index.build(bank,universe,work,report))return false;}
  return work.take(0);
 }();
 if(okay&&io.reading){
  value.nodes=static_cast<buffer<rs_induced_node>&&>(staged.nodes);value.edges=static_cast<buffer<uint64_t>&&>(staged.edges);
  value.memory.note_copy(sizeof(buffer<rs_induced_node>)+sizeof(buffer<uint64_t>));
 }
 const auto x=value.memory.tracked_copy_bytes()-a,y=scratch.tracked_copy_bytes()-b;report.copy_bytes=y>absent-x?absent:x+y;
 report.completed=okay;return okay;
}
}
namespace ogi_phylo::rs_local_contributor_detail {
struct expression_query::state {
 const expression_bank& bank;uint64_t universe{};set_index index;buffer<uint8_t> flags;bool ready{};
 state(const expression_bank& b,uint64_t n,memory_budget& m) noexcept:bank{b},universe{n},index{m},flags{m,true}{}
};
expression_query::~expression_query(){if(data_){data_->~state();memory_.deallocate(data_);}}
bool expression_query::prepare(const expression_bank& bank,uint64_t universe,rs_context_limits limits,
 expression_metrics& report,error& err) noexcept {
 report={};
 if(attempted_)return fail(err,errc::invalid_graph,0,"expression query prepared twice");
 attempted_=true;
 if(&memory_==&bank.memory||!finite(limits.work.max_work))return fail(err,errc::invalid_graph,0,"expression query needs private finite scratch");
 const auto before=memory_.tracked_copy_bytes();meter work{limits,report.work,report.cancelled,err};
 const bool okay=[&]() noexcept {
  if(!work.take())return false;
  auto* raw=memory_.allocate(sizeof(state),err);if(!raw)return false;
  data_=::new(raw) state{bank,universe,memory_};
  if(!data_->index.build(bank,universe,work,report)||!work.take(0))return false;
  data_->ready=true;return true;
 }();
 report.copy_bytes=memory_.tracked_copy_bytes()-before;report.completed=okay;return okay;
}
bool expression_query::members(uint64_t root,memory_budget& output,rs_context_limits limits,
 buffer<uint64_t>& out,expression_metrics& report,error& err) noexcept {
 report={};out.clear();
 if(!data_||!data_->ready||root>=data_->bank.nodes.size()||&output==&data_->bank.memory||!finite(limits.work.max_work))
  return fail(err,errc::invalid_graph,root,"prepared expression members unavailable");
 out=buffer<uint64_t>{output};const auto before=output.tracked_copy_bytes();meter work{limits,report.work,report.cancelled,err};
 const bool okay=[&]() noexcept {
  const auto key=data_->index.keys[size_t(root)];report.members=key.count;
  if(!work.take()||key.count>__SIZE_MAX__||!out.reserve(size_t(key.count),err))return false;
  auto cursor=data_->index.sets.begin(key);uint64_t member{};
  for(uint64_t i=0;i<key.count;++i){
   if(!work.take()||!data_->index.sets.next(cursor,member))return err.code!=errc::none?false:fail(err,errc::invalid_graph,root,"prepared member extent differs");
   if(!append(out,member,output,work))return false;}
  if(data_->index.sets.next(cursor,member))return fail(err,errc::invalid_graph,root,"prepared member extent exceeds count");
  return work.take(0);
 }();
 report.copy_bytes=output.tracked_copy_bytes()-before;report.completed=okay;if(!okay){out.clear();report.members=0;}return okay;
}
bool expression_query::clade_all(uint64_t root,const uint64_t* members,size_t count,rs_context_limits limits,
 expression_metrics& report,bool& all,error& err) noexcept {
 report={};all=false;
 if(!data_||!data_->ready||root>=data_->bank.nodes.size()||!members||!count||!finite(limits.work.max_work))
  return fail(err,errc::invalid_graph,root,"prepared expression clade request unavailable");
 const auto before=memory_.tracked_copy_bytes();meter work{limits,report.work,report.cancelled,err};bool answer{};
 const bool okay=[&]() noexcept {
  auto& index=data_->index;leaf_set_handle wanted{};
  for(size_t i=0;i<count;++i){leaf_set_handle singleton{},next{};bool overlap{};
   if(!work.take())return false;
   if(members[i]>=data_->universe||(i&&members[i-1]>=members[i]))return fail(err,errc::invalid_graph,i,"prepared clade ranks are not canonical");
   if(!index.sets.singleton(members[i],singleton,err)||!index.sets.unite(wanted,singleton,next,overlap,err))return false;
   report.set_operations+=2;wanted=next;
  }
  const auto& bank=data_->bank;auto& flags=data_->flags;flags.clear();
  if(!flags.reserve(bank.nodes.size(),err))return false;
  for(size_t id=0;id<bank.nodes.size();++id){
   if(!work.take())return false;
   const auto node=bank.nodes[id];bool has=index.sets.exact_equal(index.keys[id],wanted);++report.set_operations;
   if(!has&&node.kind==rs_induced_node_kind::product)
    has=flags[size_t(bank.edges[size_t(node.children_begin)])]||flags[size_t(bank.edges[size_t(node.children_begin+1)])];
   else if(!has&&node.kind==rs_induced_node_kind::choice){has=true;
    for(uint64_t j=0;j<node.child_count;++j){if(!work.take())return false;
     if(!flags[size_t(bank.edges[size_t(node.children_begin+j)])])has=false;}}
   if(!append(flags,uint8_t(has),memory_,work))return false;
  }
  answer=flags[size_t(root)];report.members=count;return work.take(0);
 }();
 report.copy_bytes=memory_.tracked_copy_bytes()-before;report.completed=okay;if(okay)all=answer;return okay;
}
}
