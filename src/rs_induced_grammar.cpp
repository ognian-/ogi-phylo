#include <ogi_phylo/rs_induced_grammar.hpp>
#include "rs_induced_grammar_internal.hpp"
#include "rs_conditional_chart_internal.hpp"
#include "rs_context_internal.hpp"
#include "rs_local_expression_internal.hpp"
namespace ogi_phylo {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
using meter=rs_context_detail::meter;
namespace conditional=rs_conditional_chart_detail;
bool finite(uint64_t n) noexcept{return n&&n!=none;}
bool plus(uint64_t a,uint64_t b,uint64_t& out,error& err) noexcept {
 if(a==none||b==none){out=none;return true;}
 return (checked_add(a,b,out)&&out!=none)||fail(err,errc::overflow,0,"induced finite cost overflows");
}
template<class T> bool append(buffer<T>& into,const T& value,memory_budget& memory,meter& work) noexcept {
 if(!work.take()||!into.push(value,work.err))return false;
 memory.note_copy(sizeof(T));return true;
}
struct cell {uint64_t inside[4]{},message[4]{};};
}
struct rs_induced_grammar::state {
 memory_budget& memory;rs_fold observations;storage_pool pool;leaf_set_store sets;
 buffer<rs_induced_node> nodes;buffer<leaf_set_handle> keys;buffer<uint64_t> children,members;
 uint64_t root{none};rs_induced_metrics metrics{};
 explicit state(memory_budget& m) noexcept:memory{m},nodes{m},keys{m},children{m},members{m}{}
};
const rs_fold* rs_induced_search_detail::access::observations(const rs_induced_grammar& owner) noexcept {
 return owner.data_?&owner.data_->observations:nullptr;
}
const memory_budget* rs_induced_search_detail::access::owner(const rs_induced_grammar& owner) noexcept {
 return owner.data_?&owner.data_->memory:nullptr;
}
namespace {
template<class S> bool private_query(const S& s,memory_budget& query,error& err) noexcept {
 if(&query==&s.memory)return fail(err,errc::invalid_graph,0,"induced query aliases owner");
 const memory_budget* roles[]{&query};return conditional::io_sources(s.observations,nullptr,0,roles,1,err);
}
template<class S> struct construction {
 S& out;memory_budget& scratch;const conditional::version& source;
 const rs_local_contributor_detail::expression_bank* expressions;
 rs_induced_limits limits;rs_induced_metrics& report;meter& work;
 buffer<uint64_t> leaves,ports,imported;
 construction(S& s,memory_budget& q,const conditional::version& v,
   const rs_local_contributor_detail::expression_bank* e,rs_induced_limits l,rs_induced_metrics& r,meter& w) noexcept
  :out{s},scratch{q},source{v},expressions{e},limits{l},report{r},work{w},leaves{q,true},ports{q,true},imported{q,true}{}
 bool make(rs_induced_node node,leaf_set_handle key,const uint64_t* children,size_t count,uint64_t& id) noexcept {
  if(out.nodes.size()>=limits.max_nodes||out.children.size()>limits.max_edges||count>limits.max_edges-out.children.size())
   return fail(work.err,errc::resource_limit,out.nodes.size(),"induced structure limit reached");
  node.children_begin=out.children.size();node.child_count=count;node.members=key.count;
  for(size_t i=0;i<count;++i){if(children[i]>=out.nodes.size())return fail(work.err,errc::invalid_graph,children[i],"induced child order is invalid");
   if(!append(out.children,children[i],out.memory,work))return false;}
  id=out.nodes.size();return append(out.nodes,node,out.memory,work)&&append(out.keys,key,out.memory,work);
 }
 bool product(uint64_t a,uint64_t b,uint64_t& result) noexcept {
  if(!work.take())return false;
  if(a>=out.nodes.size()||b>=out.nodes.size())return fail(work.err,errc::invalid_graph,0,"induced product child is absent");
  const auto x=out.nodes[size_t(a)],y=out.nodes[size_t(b)];
  if(!x.members&&!y.members){++report.empty_products;result=0;return true;}
  if(!x.members||!y.members){++report.unary_products;result=x.members?a:b;return true;}
  leaf_set_handle key{};bool overlap{};
  if(!out.sets.unite(out.keys[size_t(a)],out.keys[size_t(b)],key,overlap,work.err))return false;
  if(overlap)return fail(work.err,errc::invalid_graph,0,"induced product repeats members");
  uint64_t children[]{a,b};if(x.minimum_rank>y.minimum_rank){children[0]=b;children[1]=a;}
  rs_induced_node node{};node.kind=rs_induced_node_kind::product;node.minimum_rank=x.minimum_rank<y.minimum_rank?x.minimum_rank:y.minimum_rank;
  return make(node,key,children,2,result);
 }
 bool choice(const buffer<uint64_t>& options,uint64_t& result) noexcept {
  if(!work.take())return false;
  if(options.empty()||options[0]>=out.nodes.size())return fail(work.err,errc::invalid_graph,0,"induced source choice is empty");
  const auto key=out.keys[size_t(options[0])];
  for(const auto id:options){if(!work.take())return false;
   if(id>=out.nodes.size()||!out.sets.exact_equal(key,out.keys[size_t(id)]))return fail(work.err,errc::invalid_graph,id,"induced choices change members");}
  if(!key.count){result=0;++report.collapsed_choices;return true;}
  if(options.size()==1){result=options[0];++report.collapsed_choices;return true;}
  rs_induced_node node{};node.kind=rs_induced_node_kind::choice;node.minimum_rank=out.nodes[size_t(options[0])].minimum_rank;
  return make(node,key,options.data(),options.size(),result);
 }
 bool import_expressions() noexcept {
  if(!expressions)return true;
  if(!imported.reserve(expressions->nodes.size(),work.err))return false;
  for(size_t i=0;i<expressions->nodes.size();++i){
   if(!work.take())return false;
   const auto node=expressions->nodes[i];uint64_t result{};
   if(node.children_begin>expressions->edges.size()||node.child_count>expressions->edges.size()-node.children_begin)
    return fail(work.err,errc::invalid_graph,i,"induced imported edge span invalid");
   buffer<uint64_t> children{scratch,true};
   for(uint64_t j=0;j<node.child_count;++j){const auto child=expressions->edges[size_t(node.children_begin+j)];
    if(child>=i)return fail(work.err,errc::invalid_graph,i,"induced imported dependency invalid");
    if(!append(children,imported[size_t(child)],scratch,work))return false;}
   if(node.kind==rs_induced_node_kind::empty)result=0;
   else if(node.kind==rs_induced_node_kind::leaf){
    if(node.logical_leaf>=leaves.size())return fail(work.err,errc::invalid_graph,i,"induced imported rank invalid");
    result=leaves[size_t(node.logical_leaf)];
   }else if(node.kind==rs_induced_node_kind::product){
    if(children.size()!=2)return fail(work.err,errc::invalid_graph,i,"induced imported product not binary");
    if(!product(children[0],children[1],result))return false;
   }else if(node.kind==rs_induced_node_kind::choice){if(!choice(children,result))return false;}
   else return fail(work.err,errc::invalid_graph,i,"induced imported kind invalid");
   if(!append(imported,result,scratch,work))return false;
  }
  return true;
 }
 template<class Read> bool annotations(uint64_t count,Read read,uint64_t& result) noexcept {
  if(!count||count>__SIZE_MAX__)return fail(work.err,errc::invalid_graph,count,"induced annotation extent is invalid");
  buffer<uint64_t> ids{scratch,true};if(!ids.reserve(size_t(count),work.err))return false;
  for(uint64_t i=0;i<count;++i){if(!work.take())return false;
   rs_conditional_annotation node{};if(!read(i,node))return false;++report.source_annotations;uint64_t id{};
   if(node.kind==rs_conditional_annotation_kind::logical_leaf){
    if(node.value>=leaves.size())return fail(work.err,errc::invalid_graph,node.value,"induced logical rank is invalid");
    id=leaves[size_t(node.value)];
   }else if(node.kind==rs_conditional_annotation_kind::selected_reference){
    if(node.value>=ports.size()||ports[size_t(node.value)]==none)return fail(work.err,errc::invalid_graph,node.value,"induced reference is not a completed descendant");
    id=ports[size_t(node.value)];
   }else if(node.kind==rs_conditional_annotation_kind::rich_reference){
    if(node.value>=imported.size())return fail(work.err,errc::invalid_graph,node.value,"induced imported reference invalid");
    id=imported[size_t(node.value)];
   }else if(node.kind==rs_conditional_annotation_kind::binary){
    if(node.left>=i||node.right>=i)return fail(work.err,errc::invalid_graph,i,"induced annotation child order is invalid");
    if(!product(ids[size_t(node.left)],ids[size_t(node.right)],id))return false;
   }else return fail(work.err,errc::invalid_graph,i,"induced annotation kind is invalid");
   if(!append(ids,id,scratch,work))return false;
  }
  result=ids[ids.size()-1];return true;
 }
 bool compile() noexcept {
  if(!leaves.resize(size_t(report.source_leaves),work.err)||!ports.resize(size_t(report.source_ports),work.err))return false;
  for(auto& id:leaves){if(!work.take())return false;id=0;}
  for(auto& id:ports){if(!work.take())return false;id=none;}
  uint64_t empty{};if(!make({}, {},nullptr,0,empty)||empty!=0)return false;
  for(const auto rank:out.members){leaf_set_handle key{};if(!work.take()||!out.sets.singleton(rank,key,work.err))return false;
   rs_induced_node node{};node.kind=rs_induced_node_kind::leaf;node.logical_leaf=node.minimum_rank=rank;
   uint64_t id{};if(!make(node,key,nullptr,0,id))return false;leaves[size_t(rank)]=id;
  }
  if(!import_expressions())return false;
  for(uint64_t p=report.source_ports;p-- >0;){if(!work.take())return false;
   rs_conditional_port_metrics port{};if(!conditional::port(source,p,port,work.err))return false;
   if(!port.partitions)return fail(work.err,errc::invalid_graph,p,"induced source port has no partitions");
   buffer<uint64_t> rows{scratch,true};
   for(uint64_t q=0;q<port.partitions;++q){if(!work.take())return false;++report.source_partitions;
    rs_conditional_partition_metrics partition{};if(!conditional::partition_geometry(source,p,q,partition,work.err))return false;
    uint64_t sides[2]{};
    for(uint64_t side=0;side<2;++side){buffer<uint64_t> options{scratch,true};
     for(uint64_t c=0;c<partition.slot_contexts[side];++c){if(!work.take())return false;++report.source_contexts;
      rs_conditional_context_metrics context{};if(!conditional::context_geometry(source,p,q,side,c,context,work.err))return false;
      uint64_t root{};const auto read=[&](uint64_t n,rs_conditional_annotation& value) noexcept {return conditional::context_node(source,p,q,side,c,n,value,work.err);};
      if(!annotations(context.nodes,read,root)||!append(options,root,scratch,work))return false;
     }
     if(!choice(options,sides[side]))return false;
    }
    uint64_t root{};if(!product(sides[0],sides[1],root)||!append(rows,root,scratch,work))return false;
   }
   uint64_t extra{};
   if(!conditional::port_expression_root(source,p,extra,work.err))return false;
   if(extra!=none){
    if(extra>=imported.size())return fail(work.err,errc::invalid_graph,p,"induced family expression root invalid");
    if(!append(rows,imported[size_t(extra)],scratch,work))return false;
   }
   if(!choice(rows,ports[size_t(p)]))return false;
  }
  const auto read=[&](uint64_t n,rs_conditional_annotation& value) noexcept {return conditional::outside_node(source,n,value,work.err);};
  return annotations(conditional::outside_nodes(source),read,out.root);
 }
 bool compact() noexcept {
  report.built_nodes=out.nodes.size();report.built_edges=out.children.size();
  buffer<uint8_t> reached{scratch,true};buffer<uint64_t> pending{scratch,true},mapped{scratch,true};
  if(!reached.resize(out.nodes.size(),work.err)||!mapped.resize(out.nodes.size(),work.err)||!append(pending,out.root,scratch,work))return false;
  for(auto& id:mapped){if(!work.take())return false;id=none;}
  while(!pending.empty()){if(!work.take())return false;const auto id=pending[pending.size()-1];pending.pop();
   if(id>=out.nodes.size())return fail(work.err,errc::invalid_graph,id,"induced reachable node is absent");
   if(reached[size_t(id)])continue;
   reached[size_t(id)]=1;
   const auto node=out.nodes[size_t(id)];for(uint64_t j=0;j<node.child_count;++j)if(!append(pending,out.children[size_t(node.children_begin+j)],scratch,work))return false;
  }
  buffer<rs_induced_node> nodes{out.memory};buffer<leaf_set_handle> keys{out.memory};buffer<uint64_t> children{out.memory};
  for(size_t id=0;id<out.nodes.size();++id){if(!work.take())return false;if(!reached[id])continue;
   auto node=out.nodes[id];const auto old_begin=node.children_begin;node.children_begin=children.size();
   for(uint64_t j=0;j<node.child_count;++j){const auto child=out.children[size_t(old_begin+j)];
    if(child>=id||mapped[size_t(child)]==none)return fail(work.err,errc::invalid_graph,id,"induced compact child order is invalid");
    if(!append(children,mapped[size_t(child)],out.memory,work))return false;}
   mapped[id]=nodes.size();if(!append(nodes,node,out.memory,work)||!append(keys,out.keys[id],out.memory,work))return false;
  }
  out.root=mapped[size_t(out.root)];out.nodes=static_cast<buffer<rs_induced_node>&&>(nodes);
  out.keys=static_cast<buffer<leaf_set_handle>&&>(keys);out.children=static_cast<buffer<uint64_t>&&>(children);
  report.nodes=out.nodes.size();report.edges=out.children.size();return work.take(0);
 }
};
}
rs_induced_grammar::~rs_induced_grammar(){if(data_){data_->~state();memory_->deallocate(data_);}}
bool rs_induced_grammar::initialize(const rs_conditional_chart_builder& source,const uint64_t* input,size_t count,
 rs_induced_budgets budgets,rs_induced_limits limits,rs_induced_metrics& report,error& err) noexcept {
 report={};report.attempted=true;report.members=count;report.empty=!count;
 if(attempted_)return fail(err,errc::invalid_graph,0,"induced owner initialized twice");
 attempted_=true;
 if(!budgets.owner||!budgets.scratch||budgets.owner==budgets.scratch||(count&&!input)||
    !finite(limits.max_nodes)||!finite(limits.max_edges)||!limits.kernel.work.max_work||!limits.kernel.max_classes||
    !limits.kernel.tile_classes||limits.kernel.tile_classes>64)
  return fail(err,errc::invalid_graph,0,"induced construction budgets, limits or member span are invalid");
 conditional::builder_view view{};if(!conditional::configuration_access::view(source,view,err))return false;
 if(!view.model||!view.source_count||!view.ordered||!view.ordered[0]||!view.ordered[0]->usable())
  return fail(err,errc::invalid_graph,0,"induced source observation carrier is absent");
 if(conditional::configuration_access::uses_budget(source,budgets.owner)||conditional::configuration_access::uses_budget(source,budgets.scratch))
  return fail(err,errc::invalid_graph,0,"induced private budgets alias source providers");
 const auto& observations=*view.ordered[0];report.source_leaves=observations.observations().leaf_count();
 report.sites=observations.observations().site_count();report.classes=observations.observations().class_count();
 report.source_ports=conditional::port_count(*view.model);
 if(count>report.source_leaves)return fail(err,errc::invalid_graph,count,"induced selection exceeds source universe");
 if(report.source_leaves>__SIZE_MAX__||report.source_ports>__SIZE_MAX__||report.classes>limits.kernel.max_classes)
  return fail(err,errc::resource_limit,count,"induced source dimensions exceed limits");
 auto& owner=*budgets.owner;auto& scratch=*budgets.scratch;
 const auto owner_before=owner.tracked_copy_bytes(),scratch_before=scratch.tracked_copy_bytes();
 meter work{limits.kernel,report.work,report.cancelled,err};state* staged{};
 const bool completed=[&]() noexcept {
  if(!work.take())return false;
  void* raw=owner.allocate(sizeof(state),err);
  if(!raw)return false;
  staged=::new(raw) state{owner};
  if(!staged->observations.share_from(observations,err))return false;
  owner.note_copy(sizeof(void*));
  if(!staged->pool.initialize(owner,storage_backend::chain,err)||!staged->sets.initialize(owner,staged->pool,err)||!staged->members.reserve(count,err))return false;
  for(size_t i=0;i<count;++i){if(!work.take())return false;
   if(input[i]>=report.source_leaves||(i&&input[i-1]>=input[i]))return fail(err,errc::invalid_graph,i,"induced members must be sorted unique global ranks");
   if(!append(staged->members,input[i],owner,work))return false;
  }
  construction<state> build{*staged,scratch,*view.model,view.expressions,limits,report,work};
  if(!build.compile())return false;
  if(staged->root>=staged->nodes.size()||staged->nodes[size_t(staged->root)].members!=count)
   return fail(err,errc::invalid_graph,0,"induced root does not cover selected members");
  auto cursor=staged->sets.begin(staged->keys[size_t(staged->root)]);uint64_t rank{};
  for(size_t i=0;i<count;++i){if(!work.take())return false;
   if(!staged->sets.next(cursor,rank)||rank!=input[i])return fail(err,errc::invalid_graph,i,"induced root member identity differs");}
  if(!work.take()||staged->sets.next(cursor,rank))return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"induced root has extra members");
  return build.compact();
 }();
 if(staged){if(!report.built_nodes){report.built_nodes=staged->nodes.size();report.built_edges=staged->children.size();}}
 const auto a=owner.tracked_copy_bytes()-owner_before,b=scratch.tracked_copy_bytes()-scratch_before;
 report.copy_bytes=b>none-a?none:a+b;report.completed=completed;
 if(completed){staged->metrics=report;data_=staged;memory_=&owner;}
 else if(staged){staged->~state();owner.deallocate(staged);}
 return completed;
}
uint64_t rs_induced_grammar::root() const noexcept{return data_?data_->root:none;}
uint64_t rs_induced_grammar::node_count() const noexcept{return data_?data_->nodes.size():0;}
uint64_t rs_induced_grammar::edge_count() const noexcept{return data_?data_->children.size():0;}
const rs_induced_node* rs_induced_grammar::node(uint64_t id) const noexcept{return data_&&id<data_->nodes.size()?&data_->nodes[size_t(id)]:nullptr;}
uint64_t rs_induced_grammar::child(uint64_t id) const noexcept{return data_&&id<data_->children.size()?data_->children[size_t(id)]:none;}
const uint64_t* rs_induced_grammar::members() const noexcept{return data_?data_->members.data():nullptr;}
size_t rs_induced_grammar::member_count() const noexcept{return data_?data_->members.size():0;}
leaf_set_cursor rs_induced_grammar::begin_members(uint64_t id) const noexcept{return data_&&id<data_->keys.size()?data_->sets.begin(data_->keys[size_t(id)]):leaf_set_cursor{};}
bool rs_induced_grammar::next_member(leaf_set_cursor& cursor,uint64_t& rank) const noexcept{return data_&&data_->sets.next(cursor,rank);}
byte_view rs_induced_grammar::name(uint64_t rank) const noexcept{return data_?data_->observations.name(rank):byte_view{};}
bool rs_induced_grammar::mask(uint64_t rank,uint64_t site,uint8_t& out,error& err) const noexcept {
 return data_?data_->observations.mask(rank,site,out,err):fail(err,errc::invalid_graph,rank,"induced observations unavailable");
}
byte_view rs_induced_grammar::reference_identity() const noexcept {return data_?data_->observations.observations().reference_identity():byte_view{};}
uint64_t rs_induced_grammar::site_class(uint64_t site) const noexcept {return data_?data_->observations.observations().site_class(site):none;}
bool rs_induced_grammar::site_reference(uint64_t site,uint8_t& out,error& err) const noexcept {
 const auto id=site_class(site);const auto* info=data_?data_->observations.observations().class_info(id):nullptr;
 if(!info)return fail(err,errc::invalid_graph,site,"induced reference site unavailable");
 out=info->reference;return true;
}
bool rs_induced_grammar::inspect(rs_induced_metrics& out,error& err) const noexcept {
 if(!data_)return fail(err,errc::invalid_graph,0,"induced owner unavailable");
 out=data_->metrics;return true;
}
namespace {
template<class S> bool evaluate(const S& s,uint64_t c,buffer<cell>& plane,meter& work,rs_induced_response_metrics& report,error& err) noexcept {
 const auto* info=s.observations.observations().class_info(c);
 if(!info||info->reference>3)return fail(err,errc::invalid_graph,c,"induced class unavailable");
 for(size_t id=0;id<s.nodes.size();++id){if(!work.take())return false;
  const auto& node=s.nodes[id];auto& out=plane[id];
  if(node.kind==rs_induced_node_kind::empty){for(auto& cost:out.inside)cost=0;}
  else if(node.kind==rs_induced_node_kind::leaf){uint8_t mask{};
   if(!work.take()||!s.observations.mask(node.logical_leaf,info->representative_site,mask,err))return false;
   ++report.mask_lookups;
   if(!mask||mask>15)return fail(err,errc::invalid_graph,node.logical_leaf,"induced mask invalid");
   for(unsigned a=0;a<4;++a){if(!work.take())return false;out.inside[a]=(mask&(1u<<a))?0:none;}
  }else if(node.kind==rs_induced_node_kind::product){
   if(node.child_count!=2)return fail(err,errc::invalid_graph,id,"induced product arity invalid");
   const auto l=s.children[size_t(node.children_begin)],r=s.children[size_t(node.children_begin+1)];
   if(l>=id||r>=id)return fail(err,errc::invalid_graph,id,"induced product dependency invalid");
   for(unsigned a=0;a<4;++a)if(!work.take()||!plus(plane[size_t(l)].message[a],plane[size_t(r)].message[a],out.inside[a],err))return false;
  }else if(node.kind==rs_induced_node_kind::choice){
   if(!node.child_count)return fail(err,errc::invalid_graph,id,"induced choice arity invalid");
   for(auto& cost:out.inside)cost=none;
   for(uint64_t j=0;j<node.child_count;++j){const auto child=s.children[size_t(node.children_begin+j)];
    if(child>=id)return fail(err,errc::invalid_graph,id,"induced choice dependency invalid");
    for(unsigned a=0;a<4;++a){if(!work.take())return false;if(plane[size_t(child)].inside[a]<out.inside[a])out.inside[a]=plane[size_t(child)].inside[a];}
   }
  }else return fail(err,errc::invalid_graph,id,"induced kind invalid");
  for(unsigned a=0;a<4;++a){out.message[a]=none;
   for(unsigned b=0;b<4;++b){uint64_t cost{};if(!work.take()||!plus(out.inside[b],uint64_t(a!=b),cost,err))return false;
    if(cost<out.message[a])out.message[a]=cost;}
  }
  ++report.node_class_cells;
 }
 return true;
}
}
bool rs_induced_grammar::envelopes(memory_budget& query,rs_context_limits limits,buffer<rs_induced_row>& out,
 rs_induced_response_metrics& report,error& err) const noexcept {
 return envelopes(query,query,limits,out,report,err);
}
bool rs_induced_grammar::envelopes(memory_budget& query,memory_budget& output,rs_context_limits limits,buffer<rs_induced_row>& out,
 rs_induced_response_metrics& report,error& err) const noexcept {
 report={};out.clear();if(!data_)return fail(err,errc::invalid_graph,0,"induced owner unavailable");
 report.members=data_->members.size();report.classes=data_->observations.observations().class_count();report.empty=data_->members.empty();
 if(!private_query(*data_,query,err)||!private_query(*data_,output,err))return false;
 out=buffer<rs_induced_row>{output};
 const auto before=query.tracked_copy_bytes(),output_before=output.tracked_copy_bytes();meter work{limits,report.work,report.cancelled,err};
 const bool completed=[&]() noexcept {
  if(report.classes>limits.max_classes)return fail(err,errc::resource_limit,report.classes,"induced class limit reached");
  if(!work.take(0))return false;
  buffer<cell> plane{query,true};
  if(!plane.resize(data_->nodes.size(),err)||!out.reserve(size_t(report.classes),err))return false;
  for(uint64_t c=0;c<report.classes;++c){if(!work.take()||!evaluate(*data_,c,plane,work,report,err))return false;
   const auto* info=data_->observations.observations().class_info(c);rs_induced_row row{};
   row.class_id=c;row.representative_site=info->representative_site;row.weight=info->weight;row.reference=info->reference;
   const auto& root=plane[size_t(data_->root)];uint64_t minimum=none;
   for(unsigned a=0;a<4;++a){if(!work.take())return false;row.inside[a]=root.inside[a];row.message[a]=root.message[a];if(root.inside[a]<minimum)minimum=root.inside[a];}
   uint64_t inside{},reference{};
   if(minimum==none||!checked_mul(minimum,row.weight,inside)||!checked_mul(root.message[info->reference],row.weight,reference)||
    !checked_add(report.inside_relaxation,inside,report.inside_relaxation)||!checked_add(report.reference_relaxation,reference,report.reference_relaxation))
    return fail(err,errc::overflow,c,"induced weighted relaxation overflows");
   if(!append(out,row,output,work))return false;
   ++report.classes_completed;
  }
  return work.take(0);
 }();
 const auto a=query.tracked_copy_bytes()-before,b=&query==&output?0:output.tracked_copy_bytes()-output_before;
 report.copy_bytes=b>none-a?none:a+b;report.completed=completed;report.rows_retained=completed;
 if(!completed){out.clear();report.inside_relaxation=report.reference_relaxation=0;}
 return completed;
}
bool rs_induced_grammar::first_display(memory_budget& query,rs_context_limits limits,buffer<uint64_t>& out,
 rs_induced_display_metrics& report,error& err) const noexcept {
 report={};out.clear();if(!data_)return fail(err,errc::invalid_graph,0,"induced owner unavailable");
 report.members=data_->members.size();report.classes=data_->observations.observations().class_count();report.empty=data_->members.empty();
 if(!private_query(*data_,query,err))return false;
 out=buffer<uint64_t>{query};
 const auto before=query.tracked_copy_bytes();meter work{limits,report.work,report.cancelled,err};
 struct fixed {uint64_t leaf{none},left{none},right{none};};struct request {uint64_t source{},parent{none};bool right{};};
 struct message {uint64_t baseline{};uint8_t states{};};
 const bool completed=[&]() noexcept {
  if(report.classes>limits.max_classes)return fail(err,errc::resource_limit,report.classes,"induced display class limit reached");
  if(!work.take(0))return false;
  uint64_t doubled{},expected{},words{};
  if(report.members&&(!checked_mul(report.members,2,doubled)||!checked_mul(doubled-1,2,words)||words>__SIZE_MAX__))
   return fail(err,errc::overflow,report.members,"induced display size overflows");
  expected=report.members?doubled-1:0;
  buffer<fixed> tree{query,true};buffer<request> pending{query,true};buffer<uint8_t> seen{query,true};
  if(!tree.reserve(size_t(expected),err)||!out.reserve(size_t(words),err)||!seen.resize(size_t(report.members),err))return false;
  if(report.members&&!append(pending,request{data_->root},query,work))return false;
  while(!pending.empty()){if(!work.take())return false;auto next=pending[pending.size()-1];pending.pop();
   if(next.source>=data_->nodes.size())return fail(err,errc::invalid_graph,next.source,"induced selected node absent");
   while(data_->nodes[size_t(next.source)].kind==rs_induced_node_kind::choice){
    if(!work.take())return false;
    const auto& node=data_->nodes[size_t(next.source)];
    if(!node.child_count)return fail(err,errc::invalid_graph,next.source,"induced selected choice is empty");
    const auto child=data_->children[size_t(node.children_begin)];
    if(child>=next.source)return fail(err,errc::invalid_graph,next.source,"induced selected choice cycles");
    next.source=child;
   }
   const auto node=data_->nodes[size_t(next.source)];const auto id=tree.size();
   if(id>=expected)return fail(err,errc::invalid_graph,id,"induced selected display has extra nodes");
   if(!append(tree,fixed{node.logical_leaf},query,work))return false;
   if(next.parent!=none){if(next.parent>=id)return fail(err,errc::invalid_graph,id,"induced selected parent invalid");
    if(next.right)tree[size_t(next.parent)].right=id;else tree[size_t(next.parent)].left=id;}
   if(node.kind==rs_induced_node_kind::leaf){
    size_t first{},last=data_->members.size();
    while(first<last){if(!work.take())return false;const auto middle=first+(last-first)/2;
     if(data_->members[middle]<node.logical_leaf)first=middle+1;else last=middle;}
    if(first==data_->members.size()||data_->members[first]!=node.logical_leaf||seen[first])return fail(err,errc::invalid_graph,id,"induced selected leaf identity differs");
    seen[first]=1;if(!append(out,uint64_t{0},query,work)||!append(out,node.logical_leaf,query,work))return false;
   }else if(node.kind==rs_induced_node_kind::product){
    if(node.child_count!=2)return fail(err,errc::invalid_graph,id,"induced selected product is not binary");
    const auto left=data_->children[size_t(node.children_begin)],right=data_->children[size_t(node.children_begin+1)];
    if(!append(out,uint64_t{1},query,work)||!append(out,uint64_t{0},query,work)||
       !append(pending,request{right,id,true},query,work)||!append(pending,request{left,id,false},query,work))return false;
   }else return fail(err,errc::invalid_graph,id,"induced selected display has a non-tree term");
  }
  if(tree.size()!=expected||out.size()!=words)return fail(err,errc::invalid_graph,tree.size(),"induced selected display extent differs");
  for(const auto flag:seen){if(!work.take())return false;if(!flag)return fail(err,errc::invalid_graph,0,"induced selected display omits members");}
  report.nodes=tree.size();report.word_count=out.size();buffer<message> plane{query,true};if(!plane.resize(tree.size(),err))return false;
  for(uint64_t c=0;c<report.classes;++c){if(!work.take())return false;
   const auto* info=data_->observations.observations().class_info(c);
   if(!info||info->reference>3)return fail(err,errc::invalid_graph,c,"induced selected class unavailable");
   for(size_t id=tree.size();id-- >0;){if(!work.take())return false;const auto node=tree[id];auto& value=plane[id];
    if(node.leaf!=none){uint8_t mask{};if(!work.take()||!data_->observations.mask(node.leaf,info->representative_site,mask,err))return false;
     ++report.mask_lookups;if(!mask||mask>15)return fail(err,errc::invalid_graph,node.leaf,"induced selected mask invalid");value={0,mask};
    }else{
     if(node.left<=id||node.right<=id||node.left>=tree.size()||node.right>=tree.size())return fail(err,errc::invalid_graph,id,"induced selected topology invalid");
     const auto left=plane[size_t(node.left)],right=plane[size_t(node.right)];const auto intersection=uint8_t(left.states&right.states);
     uint64_t sum{};if(!work.take()||!checked_add(left.baseline,right.baseline,sum)||!checked_add(sum,uint64_t(!intersection),value.baseline))
      return err.code!=errc::none?false:fail(err,errc::overflow,id,"induced selected cost overflows");
     value.states=intersection?intersection:uint8_t(left.states|right.states);
    }
   }
   uint64_t total{},ua{},weighted{},weighted_ua{};
   if(!tree.empty()){ua=uint64_t(!(plane[0].states&(1u<<info->reference)));
    if(!checked_add(plane[0].baseline,ua,total))return fail(err,errc::overflow,c,"induced selected reference closure overflows");}
   if(!checked_mul(total,info->weight,weighted)||!checked_mul(ua,info->weight,weighted_ua)||
      !checked_add(report.score,weighted,report.score)||!checked_add(report.ua_score,weighted_ua,report.ua_score))
    return fail(err,errc::overflow,c,"induced selected weighted score overflows");
   ++report.classes_completed;
  }
  return work.take(0);
 }();
 report.copy_bytes=query.tracked_copy_bytes()-before;report.completed=report.scored=completed;
 if(!completed){out.clear();report.word_count=0;report.score=report.ua_score=0;}
 return completed;
}
} // namespace ogi_phylo
