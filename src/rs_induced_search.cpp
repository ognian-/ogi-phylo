#include <ogi_phylo/rs_induced_search.hpp>
#include "rs_induced_grammar_internal.hpp"
#include "rs_conditional_chart_internal.hpp"
#include "rs_context_internal.hpp"

namespace ogi_phylo {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
using meter=rs_context_detail::meter;
using rs_context_detail::sum_cost;
bool finite(uint64_t value) noexcept {return value&&value!=none;}
template<class T> bool append(buffer<T>& bank,const T& value,memory_budget& memory,meter& work) noexcept {
  if(!work.take()||!bank.push(value,work.err))return false;
  memory.note_copy(sizeof(T));return true;
}
bool same_key(const buffer<uint64_t>& a,const buffer<uint64_t>& b,meter& work,bool& equal) noexcept {
  equal=false;
  if(a.size()!=b.size())return true;
  for(size_t i=0;i<a.size();++i){
    if(!work.take())return false;
    if(a[i]!=b[i])return true;
  }
  equal=true;return true;
}
// The fixed carrier's physical child order need not be induced-key order.
bool identity_key(const rs_fold& carrier,uint64_t cut,buffer<uint64_t>& key,
    memory_budget& scratch,meter& work) noexcept {
  rs_context_detail::fixed_tree tree{scratch};
  if(!rs_context_detail::prepare_tree(carrier,cut,cut,tree,work))return false;
  buffer<uint64_t> minimum{scratch,true},pending{scratch,true};
  if(!minimum.resize(tree.nodes.size(),work.err))return false;
  for(size_t i=tree.nodes.size();i-- >0;){
    if(!work.take())return false;
    const auto& node=tree.nodes[i];
    if(node.logical_leaf!=none){
      if(node.child_count)return fail(work.err,errc::invalid_graph,node.source,"induced search identity leaf has children");
      minimum[i]=node.logical_leaf;
    }else{
      if(node.child_count!=2)return fail(work.err,errc::unsupported,node.source,"induced search identity cut must be binary");
      const auto a=tree.children[size_t(node.children_begin)],b=tree.children[size_t(node.children_begin+1)];
      if(a<=i||b<=i||a>=tree.nodes.size()||b>=tree.nodes.size())
        return fail(work.err,errc::invalid_graph,node.source,"induced search identity dependency is invalid");
      minimum[i]=minimum[size_t(a)]<minimum[size_t(b)]?minimum[size_t(a)]:minimum[size_t(b)];
    }
    scratch.note_copy(sizeof(uint64_t));
  }
  if(!append(pending,uint64_t{0},scratch,work))return false;
  while(!pending.empty()){
    if(!work.take())return false;
    const auto id=pending[pending.size()-1];pending.pop();const auto& node=tree.nodes[size_t(id)];
    if(node.logical_leaf!=none){
      if(!append(key,uint64_t{0},scratch,work)||!append(key,node.logical_leaf,scratch,work))return false;
    }else{
      auto a=tree.children[size_t(node.children_begin)],b=tree.children[size_t(node.children_begin+1)];
      if(minimum[size_t(a)]>minimum[size_t(b)]){const auto swap=a;a=b;b=swap;}
      if(!append(key,uint64_t{1},scratch,work)||!append(key,uint64_t{0},scratch,work)||
         !append(pending,b,scratch,work)||!append(pending,a,scratch,work))return false;
    }
  }
  return true;
}
struct cell {uint64_t inside[4]{},message[4]{};};
struct decision {uint64_t node{},next{};};
struct search {
  const rs_induced_grammar& grammar;const rs_fold& carrier;const rs_context& context;
  memory_budget& output;memory_budget& scratch;meter& work;rs_induced_search_metrics& report;
  buffer<uint64_t>& result;buffer<uint64_t> selectors,pending,key,identity;
  buffer<decision> decisions;buffer<cell> plane;
  uint64_t expected_words{};
  search(const rs_induced_grammar& g,const rs_fold& c,const rs_context& x,memory_budget& o,
      memory_budget& q,meter& w,rs_induced_search_metrics& r,buffer<uint64_t>& out) noexcept
    :grammar{g},carrier{c},context{x},output{o},scratch{q},work{w},report{r},result{out},
     selectors{q,true},pending{q,true},key{q,true},identity{q,true},decisions{q,true},plane{q,true}{}
  bool selected_child(uint64_t id,const rs_induced_node& node,uint64_t ordinal,uint64_t& child) noexcept {
    if(ordinal>=node.child_count)return fail(work.err,errc::invalid_graph,id,"induced search choice ordinal is invalid");
    uint64_t edge{};
    if(!checked_add(node.children_begin,ordinal,edge))return fail(work.err,errc::overflow,id,"induced search edge overflows");
    child=grammar.child(edge);
    return child<id||fail(work.err,errc::invalid_graph,id,"induced search child is not before parent");
  }
  bool next_choice(uint64_t& unresolved) noexcept;
  bool evaluate(uint64_t& total) noexcept;
  bool make_key() noexcept;
  bool run(uint64_t cut,rs_induced_search_limits limits) noexcept;
};
// Only choices reached in this prefix branch. Nonempty product children have
// disjoint members, so a node cannot occur twice in one displayed tree.
bool search::next_choice(uint64_t& unresolved) noexcept {
  unresolved=none;pending.clear();
  if(!append(pending,grammar.root(),scratch,work))return false;
  while(!pending.empty()){
    if(!work.take())return false;
    const auto id=pending[pending.size()-1];pending.pop();const auto* node=grammar.node(id);
    if(!node)return fail(work.err,errc::invalid_graph,id,"induced search reached node is absent");
    if(node->kind==rs_induced_node_kind::choice){
      if(selectors[size_t(id)]==none){unresolved=id;return true;}
      uint64_t child{};
      if(!selected_child(id,*node,selectors[size_t(id)],child)||!append(pending,child,scratch,work))return false;
    }else if(node->kind==rs_induced_node_kind::product){
      uint64_t left{},right{};
      if(node->child_count!=2||!selected_child(id,*node,0,left)||!selected_child(id,*node,1,right))
        return work.err.code!=errc::none?false:fail(work.err,errc::invalid_graph,id,"induced search product is not binary");
      if(!append(pending,right,scratch,work)||!append(pending,left,scratch,work))return false;
    }else if(node->kind!=rs_induced_node_kind::leaf)
      return fail(work.err,errc::invalid_graph,id,"induced search reached epsilon in nonempty display");
  }
  return true;
}
bool search::evaluate(uint64_t& total) noexcept {
  total=0;uint64_t classes{};
  for(uint64_t c=0;c<report.classes;++c){
    if(!work.take())return false;
    const auto* row=context.row(c);const auto* info=carrier.observations().class_info(c);
    if(!row||!info||row->class_id!=c||row->representative_site!=info->representative_site||
       row->weight!=info->weight||row->reference!=info->reference||info->reference>3)
      return fail(work.err,errc::invalid_graph,c,"induced search current class/context binding differs");
    for(uint64_t id=0;id<report.nodes;++id){
      if(!work.take())return false;
      const auto* node=grammar.node(id);auto& value=plane[size_t(id)];
      if(!node)return fail(work.err,errc::invalid_graph,id,"induced search numeric node is absent");
      if(node->kind==rs_induced_node_kind::empty){
        for(auto& cost:value.inside)cost=0;
      }else if(node->kind==rs_induced_node_kind::leaf){
        uint8_t mask{};
        if(!work.take()||!grammar.mask(node->logical_leaf,info->representative_site,mask,work.err))return false;
        ++report.mask_lookups;
        if(!mask||mask>15)return fail(work.err,errc::invalid_graph,node->logical_leaf,"induced search leaf mask is invalid");
        for(unsigned a=0;a<4;++a){
          if(!work.take())return false;
          value.inside[a]=(mask&(1u<<a))?0:none;
        }
      }else if(node->kind==rs_induced_node_kind::product){
        uint64_t left{},right{};
        if(node->child_count!=2||!selected_child(id,*node,0,left)||!selected_child(id,*node,1,right))
          return work.err.code!=errc::none?false:fail(work.err,errc::invalid_graph,id,"induced search numeric product is not binary");
        for(unsigned a=0;a<4;++a)
          if(!work.take()||!sum_cost(plane[size_t(left)].message[a],plane[size_t(right)].message[a],value.inside[a],work.err))return false;
      }else if(node->kind==rs_induced_node_kind::choice){
        if(!node->child_count)return fail(work.err,errc::invalid_graph,id,"induced search numeric choice is empty");
        for(auto& cost:value.inside)cost=none;
        const auto selected=selectors[size_t(id)];
        const auto first=selected==none?uint64_t{0}:selected;
        const auto count=selected==none?node->child_count:uint64_t{1};
        for(uint64_t j=0;j<count;++j){
          uint64_t child{};
          if(!selected_child(id,*node,first+j,child))return false;
          for(unsigned a=0;a<4;++a){
            if(!work.take())return false;
            if(plane[size_t(child)].inside[a]<value.inside[a])value.inside[a]=plane[size_t(child)].inside[a];
          }
        }
      }else return fail(work.err,errc::invalid_graph,id,"induced search node kind is invalid");
      for(unsigned a=0;a<4;++a){
        value.message[a]=none;
        for(unsigned b=0;b<4;++b){
          uint64_t cost{};
          if(!work.take()||!sum_cost(value.inside[b],uint64_t(a!=b),cost,work.err))return false;
          if(cost<value.message[a])value.message[a]=cost;
        }
      }
      ++report.node_class_cells;
    }
    const auto& root=plane[size_t(grammar.root())];uint64_t minimum=none;
    for(unsigned a=0;a<4;++a){
      uint64_t cost{};
      if(!work.take()||!sum_cost(root.inside[a],row->incoming[a],cost,work.err))return false;
      if(cost<minimum)minimum=cost;
    }
    uint64_t weighted{};
    if(minimum==none||!checked_mul(minimum,row->weight,weighted)||!checked_add(total,weighted,total)||total==none)
      return fail(work.err,errc::overflow,c,"induced search contextual total overflows");
    ++classes;
    if(classes>report.classes_completed)report.classes_completed=classes;
  }
  return true;
}
bool search::make_key() noexcept {
  key.clear();pending.clear();
  if(!append(pending,grammar.root(),scratch,work))return false;
  while(!pending.empty()){
    if(!work.take())return false;
    const auto id=pending[pending.size()-1];pending.pop();const auto* node=grammar.node(id);
    if(!node)return fail(work.err,errc::invalid_graph,id,"induced search key node is absent");
    if(node->kind==rs_induced_node_kind::choice){
      uint64_t child{};
      if(!selected_child(id,*node,selectors[size_t(id)],child)||!append(pending,child,scratch,work))return false;
    }else if(node->kind==rs_induced_node_kind::leaf){
      if(!append(key,uint64_t{0},scratch,work)||!append(key,node->logical_leaf,scratch,work))return false;
    }else if(node->kind==rs_induced_node_kind::product){
      uint64_t left{},right{};
      if(node->child_count!=2||!selected_child(id,*node,0,left)||!selected_child(id,*node,1,right))
        return work.err.code!=errc::none?false:fail(work.err,errc::invalid_graph,id,"induced search key product is not binary");
      if(!append(key,uint64_t{1},scratch,work)||!append(key,uint64_t{0},scratch,work)||
         !append(pending,right,scratch,work)||!append(pending,left,scratch,work))return false;
    }else return fail(work.err,errc::invalid_graph,id,"induced search key contains epsilon");
    if(key.size()>expected_words)return fail(work.err,errc::invalid_graph,id,"induced search key has too many nodes");
  }
  return key.size()==expected_words||fail(work.err,errc::invalid_graph,key.size(),"induced search key extent differs");
}
bool search::run(uint64_t cut,rs_induced_search_limits limits) noexcept {
  uint64_t twice{};
  if(!checked_mul(report.members,2,twice)||!checked_mul(twice-1,2,expected_words)||expected_words>__SIZE_MAX__)
    return fail(work.err,errc::overflow,report.members,"induced search endpoint extent overflows");
  if(!selectors.resize(size_t(report.nodes),work.err)||!plane.resize(size_t(report.nodes),work.err)||
     !key.reserve(size_t(expected_words),work.err)||!identity.reserve(size_t(expected_words),work.err)||
     !result.reserve(size_t(expected_words),work.err))return false;
  for(auto& selector:selectors){
    if(!work.take())return false;
    selector=none;scratch.note_copy(sizeof(uint64_t));
  }
  if(!identity_key(carrier,cut,identity,scratch,work))return false;
  if(identity.size()!=expected_words)return fail(work.err,errc::invalid_graph,cut,"induced search identity extent differs");
  for(;;){
    if(!work.take(0))return false;
    if(report.prefixes==limits.max_prefixes){report.stop=rs_induced_search_stop::prefix_limit;break;}
    ++report.prefixes;uint64_t unresolved{};
    if(!next_choice(unresolved))return false;
    const bool complete=unresolved==none;
    if(complete){
      if(report.objectives==limits.max_objectives){report.stop=rs_induced_search_stop::objective_limit;break;}
      ++report.objectives;
    }
    uint64_t bound{};
    if(!evaluate(bound))return false;
    if(complete){
      ++report.objectives_completed;
      if(!make_key())return false;
      bool same{};
      if(!same_key(key,identity,work,same))return false;
      if(same){
        ++report.identities;
        if(bound!=report.baseline_total)return fail(work.err,errc::invalid_graph,cut,"induced search identity total differs from true context");
      }else if(!report.candidate_available||bound<report.candidate_total){
        result.clear();
        for(const auto word:key)if(!append(result,word,output,work))return false;
        report.candidate_total=bound;report.candidate_available=true;
      }
    }else if(!report.candidate_available||bound<report.candidate_total){
      selectors[size_t(unresolved)]=0;scratch.note_copy(sizeof(uint64_t));
      if(!append(decisions,decision{unresolved,1},scratch,work))return false;
      ++report.branches;continue;
    }else ++report.pruned;
    bool advanced{};
    while(!decisions.empty()){
      if(!work.take())return false;
      auto& branch=decisions[decisions.size()-1];const auto* node=grammar.node(branch.node);
      if(!node||node->kind!=rs_induced_node_kind::choice)
        return fail(work.err,errc::invalid_graph,branch.node,"induced search decision node is invalid");
      selectors[size_t(branch.node)]=none;scratch.note_copy(sizeof(uint64_t));
      if(branch.next<node->child_count){
        selectors[size_t(branch.node)]=branch.next++;scratch.note_copy(2*sizeof(uint64_t));
        ++report.branches;advanced=true;break;
      }
      decisions.pop();
    }
    if(!advanced){report.completed=report.optimal=true;return work.take(0);}
  }
  report.censored=true;return work.take(0);
}
}
static bool search_selected(const rs_induced_grammar& grammar,const rs_fold& current,uint64_t cut,bool whole,
    memory_budget& output,memory_budget& scratch,rs_induced_search_limits limits,
    buffer<uint64_t>& out,rs_induced_search_metrics& report,error& err) noexcept {
  report={};report.attempted=true;report.root_cut=whole;out.clear();
  const auto* observations=rs_induced_search_detail::access::observations(grammar);
  const auto* owner=rs_induced_search_detail::access::owner(grammar);
  if(!observations||!current.usable())return fail(err,errc::invalid_graph,cut,"induced search needs ready grammar/current owners");
  if(&output==&scratch||owner==&output||owner==&scratch)
    return fail(err,errc::invalid_graph,cut,"induced search needs private distinct providers");
  const rs_fold* sources[]{observations};const memory_budget* roles[]{&output,&scratch};
  if(!rs_conditional_chart_detail::io_sources(current,sources,1,roles,2,err))return false;
  if(!finite(limits.kernel.work.max_work)||!finite(limits.kernel.max_classes)||
     !limits.kernel.tile_classes||limits.kernel.tile_classes>64||!finite(limits.max_prefixes)||!finite(limits.max_objectives))
    return fail(err,errc::invalid_graph,cut,"induced search limits must be positive and finite");
  report.members=grammar.member_count();report.classes=current.observations().class_count();
  report.nodes=grammar.node_count();report.edges=grammar.edge_count();
  const auto* selected=current.node(cut);
  if(!selected||((cut==current.root())!=whole)||!report.members||selected->clade.count!=report.members)
    return fail(err,errc::unsupported,cut,"induced search needs an exact selected nonempty current clade");
  if(report.classes>limits.kernel.max_classes)
    return fail(err,errc::resource_limit,report.classes,"induced search class limit reached");
  if(!report.nodes||grammar.root()>=report.nodes||report.nodes>__SIZE_MAX__)
    return fail(err,errc::invalid_graph,cut,"induced search grammar root is invalid");
  out=buffer<uint64_t>{output};
  const auto output_before=output.tracked_copy_bytes(),scratch_before=scratch.tracked_copy_bytes();
  meter work{limits.kernel,report.work,report.cancelled,err};
  const auto remaining=[&]() noexcept {auto k=limits.kernel;k.work.max_work-=report.work;return k;};
  const auto absorb=[&](uint64_t cost,bool cancelled) noexcept {
    report.cancelled|=cancelled;
    if(cost>limits.kernel.work.max_work-report.work)
      return fail(err,errc::overflow,cost,"induced search nested WORK exceeds allowance");
    report.work+=cost;return true;
  };
  const bool okay=[&]() noexcept {
    if(!work.take(0))return false;
    auto cursor=current.begin_clade(cut);uint64_t rank{};
    for(size_t i=0;i<grammar.member_count();++i){
      if(!work.take())return false;
      if(!current.next_clade(cursor,rank)||rank!=grammar.members()[i])
        return fail(err,errc::unsupported,cut,"induced search selected members differ from current clade");
    }
    if(!work.take())return false;
    if(current.next_clade(cursor,rank))return fail(err,errc::invalid_graph,cut,"induced search current clade exceeds its extent");
    const bool compatible=current.compatible_with(*observations,scratch,remaining().work,report.compatibility,err);
    report.compatibility_work=report.compatibility.work;
    if(!absorb(report.compatibility.work,false)||!compatible||!work.take(0))return false;
    if(!report.compatibility.compatible)return fail(err,errc::unsupported,cut,"induced search original observations differ");
    rs_context context;rs_context_metrics contextual{};
    const bool prepared=context.initialize(current,cut,output,scratch,remaining(),contextual,err);
    report.context_work=contextual.work;
    if(!absorb(contextual.work,contextual.cancelled)||!prepared||!work.take(0))return false;
    if(!contextual.prepared||contextual.classes_completed!=report.classes||contextual.identity_total!=contextual.baseline_total)
      return fail(err,errc::invalid_graph,cut,"induced search true exterior context is incomplete");
    report.baseline_total=contextual.baseline_total;
    const auto before=report.work;
    search query{grammar,current,context,output,scratch,work,report,out};
    const bool searched=query.run(cut,limits);
    report.search_work=report.work-before;
    if(!searched)return false;
    report.best_total=report.candidate_available&&report.candidate_total<report.baseline_total?report.candidate_total:report.baseline_total;
    report.improved=report.best_total<report.baseline_total;report.word_count=out.size();
    return work.take(0);
  }();
  const auto a=output.tracked_copy_bytes()-output_before,b=scratch.tracked_copy_bytes()-scratch_before;
  report.copy_bytes=b>none-a?none:a+b;
  if(!okay){
    out.clear();report.word_count=report.baseline_total=report.candidate_total=report.best_total=0;
    report.completed=report.optimal=report.censored=report.candidate_available=report.improved=false;
  }
  return okay;
}
bool rs_induced_search_context(const rs_induced_grammar& grammar,const rs_fold& current,uint64_t cut,
    memory_budget& output,memory_budget& scratch,rs_induced_search_limits limits,
    buffer<uint64_t>& out,rs_induced_search_metrics& report,error& err) noexcept {
  return search_selected(grammar,current,cut,false,output,scratch,limits,out,report,err);
}
bool rs_induced_search_whole(const rs_induced_grammar& grammar,const rs_fold& current,
    memory_budget& output,memory_budget& scratch,rs_induced_search_limits limits,
    buffer<uint64_t>& out,rs_induced_search_metrics& report,error& err) noexcept {
  return search_selected(grammar,current,current.root(),true,output,scratch,limits,out,report,err);
}
}
