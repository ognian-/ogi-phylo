#include "rs_local_nni_response_internal.hpp"
#include "rs_local_endpoint_context_internal.hpp"

namespace ogi_phylo::rs_local_nni_detail {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
using rs_context_detail::cost_row;
using rs_context_detail::message;
using rs_context_detail::meter;
using rs_context_detail::sum_cost;

bool add(uint64_t& to,uint64_t amount,error& err) noexcept {
  return checked_add(to,amount,to)||fail(err,errc::overflow,0,"NNI response counter overflows");
}
bool visit(meter& work,uint64_t& cells) noexcept {
  return work.take()&&add(cells,1,work.err);
}
bool valid(const message& value,error& err) noexcept {
  return (value.states&&value.states<=15&&value.minimum!=none)||
    fail(err,errc::invalid_graph,0,"NNI inside message is unavailable");
}
bool attached(const message& value,unsigned state,uint64_t& out,meter& work) noexcept {
  if(!work.take()||!valid(value,work.err))return false;
  return sum_cost(value.minimum,uint64_t(!(value.states&(1u<<state))),out,work.err);
}
bool store_message(message* out,const message& value,memory_budget& memory,meter& work,metrics& report) noexcept {
  uint64_t copies{};
  if(!checked_add(report.copy_bytes,sizeof(message),copies))
    return fail(work.err,errc::overflow,0,"NNI inside copies overflow");
  if(!work.take())return false;
  ::new(static_cast<void*>(out)) message{value};
  memory.note_copy(sizeof(message));report.copy_bytes=copies;return true;
}
bool store_row(cost_row* out,const cost_row& value,memory_budget& memory,meter& work,metrics& report) noexcept {
  uint64_t copies{};
  if(!checked_add(report.copy_bytes,sizeof(cost_row),copies))
    return fail(work.err,errc::overflow,0,"NNI outside copies overflow");
  if(!work.take(4))return false;
  ::new(static_cast<void*>(out)) cost_row{value};
  memory.note_copy(sizeof(cost_row));report.copy_bytes=copies;return true;
}
bool children(const rs_context_detail::fixed_tree& tree,uint64_t id,uint64_t (&out)[2],error& err) noexcept {
  if(id>=tree.nodes.size())return fail(err,errc::invalid_graph,id,"NNI node is unavailable");
  const auto& node=tree.nodes[size_t(id)];
  if(node.logical_leaf!=none||node.child_count!=2||node.children_begin>tree.children.size()||
     2>tree.children.size()-node.children_begin)
    return fail(err,errc::invalid_graph,id,"NNI node is not fixed binary");
  out[0]=tree.children[size_t(node.children_begin)];out[1]=tree.children[size_t(node.children_begin+1)];
  if(out[0]<=id||out[1]<=id||out[0]>=tree.nodes.size()||out[1]>=tree.nodes.size()||out[0]==out[1]||
     tree.nodes[size_t(out[0])].parent!=id||tree.nodes[size_t(out[1])].parent!=id)
    return fail(err,errc::invalid_graph,id,"NNI child geometry is invalid");
  return true;
}
bool upward(const rs_fold& source,const rs_context_detail::fixed_tree& tree,uint64_t site,
    uint64_t column,uint64_t stride,message* rows,memory_budget& memory,meter& work,metrics& report) noexcept {
  for(size_t id=tree.nodes.size();id-- >0;){
    if(!visit(work,report.node_class_cells))return false;
    const auto& node=tree.nodes[id];message result{};
    if(node.logical_leaf!=none){
      uint8_t mask{};
      if(!work.take()||!source.mask(node.logical_leaf,site,mask,work.err))return false;
      if(!mask||mask>15)return fail(work.err,errc::invalid_graph,node.logical_leaf,"NNI logical mask is invalid");
      result={0,mask};
    }else{
      uint64_t links[2];if(!children(tree,id,links,work.err))return false;
      uint64_t costs[4];
      for(unsigned state=0;state<4;++state){uint64_t cost{};
        for(unsigned side=0;side<2;++side){uint64_t part{};
          if(!attached(rows[size_t(links[side]*stride+column)],state,part,work)||
             !sum_cost(cost,part,cost,work.err))return false;
        }
        costs[state]=cost;
      }
      auto minimum=costs[0];for(unsigned state=1;state<4;++state)if(costs[state]<minimum)minimum=costs[state];
      if(minimum==none)return fail(work.err,errc::invalid_graph,id,"NNI inside form has no state");
      uint8_t states{};for(unsigned state=0;state<4;++state)if(costs[state]==minimum)states|=uint8_t(1u<<state);
      result={minimum,states};
    }
    if(!store_message(rows+size_t(id*stride+column),result,memory,work,report))return false;
  }
  return true;
}
bool descend(const cost_row& incoming,const message& sibling,cost_row& out,meter& work) noexcept {
  uint64_t joined[4];
  for(unsigned state=0;state<4;++state){uint64_t side{};
    if(!attached(sibling,state,side,work)||!work.take()||
       !sum_cost(incoming.cost[state],side,joined[state],work.err))return false;
  }
  for(unsigned state=0;state<4;++state){auto best=none;
    for(unsigned parent=0;parent<4;++parent){uint64_t cost{};
      if(!work.take()||!sum_cost(joined[parent],uint64_t(state!=parent),cost,work.err))return false;
      if(cost<best)best=cost;
    }
    if(best==none)return fail(work.err,errc::invalid_graph,0,"NNI outside form has no state");
    out.cost[state]=best;
  }
  return true;
}
bool free_root(const cost_row& parent,cost_row& out,meter& work) noexcept {
  for(unsigned state=0;state<4;++state){auto best=none;
    for(unsigned outside=0;outside<4;++outside){uint64_t cost{};
      if(!work.take()||!sum_cost(parent.cost[outside],uint64_t(state!=outside),cost,work.err))return false;
      if(cost<best)best=cost;
    }
    if(best==none)return fail(work.err,errc::invalid_graph,0,"NNI free outside root has no state");
    out.cost[state]=best;
  }
  return true;
}
bool weighted(uint64_t fixed,uint64_t free,uint64_t weight,uint64_t& total,uint64_t& ua,error& err) noexcept {
  if(fixed==none||free==none||free>fixed||fixed-free>1)
    return fail(err,errc::invalid_graph,0,"NNI fixed/free closures disagree");
  return (checked_mul(fixed,weight,total)&&checked_mul(fixed-free,weight,ua))||
    fail(err,errc::overflow,0,"NNI weighted closure overflows");
}
bool identity(const message& root,const rs_context_row& outside,const cost_row& free,
    uint64_t& total,uint64_t& ua,meter& work) noexcept {
  auto fixed_min=none,free_min=none;
  for(unsigned state=0;state<4;++state){uint64_t part{},fixed{},open{};
    if(!attached(root,state,part,work)||!work.take(2)||
       !sum_cost(part,outside.outside[state],fixed,work.err)||!sum_cost(part,free.cost[state],open,work.err))return false;
    if(fixed<fixed_min)fixed_min=fixed;
    if(open<free_min)free_min=open;
  }
  if(!work.take())return false;
  return weighted(fixed_min,free_min,outside.weight,total,ua,work.err);
}
bool alternative(const message& upper,const message& low_a,const message& low_b,
    const cost_row& fixed,const cost_row& free,uint64_t weight,
    uint64_t& total,uint64_t& ua,meter& work,metrics& report) noexcept {
  if(!visit(work,report.edge_class_cells))return false;
  uint64_t upper_rows[4],a_rows[4],b_rows[4];
  for(unsigned state=0;state<4;++state)
    if(!attached(upper,state,upper_rows[state],work)||!attached(low_a,state,a_rows[state],work)||
       !attached(low_b,state,b_rows[state],work))return false;
  auto fixed_min=none,free_min=none;
  // One literal sixteen-state closure for each NNI alternative. F and G use
  // the identical local tuple; only the full outside component differs.
  for(unsigned parent=0;parent<4;++parent)for(unsigned child=0;child<4;++child){
    if(!work.take())return false;
    uint64_t local{},f{},g{};
    if(!sum_cost(upper_rows[parent],a_rows[child],local,work.err)||
       !sum_cost(local,b_rows[child],local,work.err)||
       !sum_cost(local,uint64_t(parent!=child),local,work.err)||
       !sum_cost(local,fixed.cost[parent],f,work.err)||!sum_cost(local,free.cost[parent],g,work.err))return false;
    if(f<fixed_min)fixed_min=f;
    if(g<free_min)free_min=g;
  }
  if(!work.take())return false;
  return weighted(fixed_min,free_min,weight,total,ua,work.err);
}
} // namespace

bool responses::evaluate(const rs_fold& source,const rs_context& context,
    const rs_local_endpoint_detail::context_profile& profile,const rs_context_detail::fixed_tree& tree,
    patterns pattern,ogi::span<const edge> edges,rs_context_limits limits,metrics& report,error& err) noexcept {
  report={};err={};ready_=false;edge_count_=0;
  inside_.clear();fixed_.clear();free_.clear();totals_.clear();
  meter work{limits,report.work,report.cancelled,err};
  const bool completed=[&]() noexcept {
    if(!work.take())return false;
    if(!source.usable())return fail(err,errc::invalid_graph,0,"NNI source is unavailable");
    const auto* basis=context.carrier_view(err);
    if(!basis)return false;
    const auto classes=source.observations().class_count(),nodes=uint64_t(tree.nodes.size());
    if(!source.shares_backing(*basis)||&source.observations()!=&basis->observations()||
       !profile.matches(context)||profile.row_count()!=classes||context.row_count()!=classes||pattern.classes!=classes||
       !classes||!limits.max_classes||!limits.tile_classes||limits.tile_classes>64||!nodes||tree.cut!=0||
       tree.nodes[0].parent!=none||(edges.size()&&!edges.data)||(pattern.active.size()&&!pattern.active.data)||
       pattern.constant_ua>pattern.constant_total||
       (!pattern.indexed&&(pattern.active.size()||pattern.constant_total||pattern.constant_ua)))
      return fail(err,errc::invalid_graph,0,"NNI response input or current binding is invalid");
    if(classes>limits.max_classes)return fail(err,errc::resource_limit,classes,"NNI global class limit reached");
    const auto active=pattern.indexed?uint64_t(pattern.active.size()):classes;
    if(active>classes)return fail(err,errc::invalid_graph,active,"NNI active class extent is invalid");
    for(size_t i=0;i<pattern.active.size();++i){
      if(!work.take())return false;
      if(pattern.active[i]>=classes||(i&&pattern.active[i-1]>=pattern.active[i]))
        return fail(err,errc::invalid_graph,i,"NNI active class IDs are not exact ordered global IDs");
    }
    uint64_t leaves{};
    for(uint64_t id=0;id<nodes;++id){
      if(!work.take())return false;
      const auto& node=tree.nodes[size_t(id)];
      if(id&&node.parent>=id)return fail(err,errc::invalid_graph,id,"NNI local parent order is invalid");
      if(node.logical_leaf!=none){
        if(node.child_count||node.logical_leaf>=source.observations().leaf_count())
          return fail(err,errc::invalid_graph,id,"NNI local leaf is invalid");
        if(!add(leaves,1,err))return false;
      }else{uint64_t links[2];if(!children(tree,id,links,err))return false;}
    }
    uint64_t binary_nodes{};
    if(!leaves||!checked_mul(leaves,2,binary_nodes)||binary_nodes-1!=nodes||tree.members.size()!=leaves)
      return fail(err,errc::invalid_graph,nodes,"NNI complete binary geometry differs");
    for(size_t e=0;e<edges.size();++e){
      if(!work.take())return false;
      const auto child=edges[e].child;
      if(!child||child>=nodes)return fail(err,errc::invalid_graph,e,"NNI central edge is unavailable");
      uint64_t lower[2],upper[2];
      if(!children(tree,child,lower,err)||!children(tree,tree.nodes[size_t(child)].parent,upper,err))return false;
      if(upper[0]!=child&&upper[1]!=child)
        return fail(err,errc::invalid_graph,e,"NNI central edge is not current");
    }
    uint64_t candidates{},cells{},bytes{};
    const auto width=active<limits.tile_classes?active:limits.tile_classes;
    if(!checked_mul(edges.size(),2,candidates)||candidates>__SIZE_MAX__||
       !checked_mul(nodes,width,cells)||cells>__SIZE_MAX__||
       !checked_mul(cells,sizeof(cost_row),bytes)||bytes>__SIZE_MAX__||
       !checked_mul(candidates,sizeof(dual),bytes)||bytes>__SIZE_MAX__)
      return fail(err,errc::overflow,0,"NNI response banks overflow");
    // Exact raw reservations: every numerical object starts its lifetime in a
    // charged publication below, not in an unmetered resize-zero loop.
    if(cells){
      if(!work.take()||!inside_.reserve(size_t(cells),err))return false;
      if(candidates&&(!work.take()||!fixed_.reserve(size_t(cells),err)||
         !work.take()||!free_.reserve(size_t(cells),err)))return false;
    }
    if(candidates&&(!work.take()||!totals_.reserve(size_t(candidates),err)))return false;
    for(uint64_t at=0;at<candidates;++at){
      uint64_t copies{};if(!checked_add(report.copy_bytes,sizeof(dual),copies))
        return fail(err,errc::overflow,at,"NNI subtotal initialization copies overflow");
      if(!work.take(2))return false;
      ::new(static_cast<void*>(totals_.data()+size_t(at))) dual{pattern.constant_total,pattern.constant_ua};
      memory_.note_copy(sizeof(dual));report.copy_bytes=copies;
      if(!active&&!add(report.candidates_completed,1,err))return false;
    }
    uint64_t identity_copies{};
    if(!checked_add(report.copy_bytes,2*sizeof(uint64_t),identity_copies))
      return fail(err,errc::overflow,0,"NNI identity initialization copies overflow");
    if(!work.take(2))return false;
    identity_total_=pattern.constant_total;identity_ua_=pattern.constant_ua;
    memory_.note_copy(2*sizeof(uint64_t));report.copy_bytes=identity_copies;
    report.classes_completed=classes-active;
    const auto accumulate=[&](uint64_t& total,uint64_t& ua,uint64_t t,uint64_t u) noexcept {
      uint64_t next_total{},next_ua{},copies{};
      if(!checked_add(total,t,next_total)||!checked_add(ua,u,next_ua)||
         !checked_add(report.copy_bytes,2*sizeof(uint64_t),copies))
        return fail(err,errc::overflow,0,"NNI weighted subtotals overflow");
      if(!work.take(2))return false;
      total=next_total;ua=next_ua;memory_.note_copy(2*sizeof(uint64_t));report.copy_bytes=copies;return true;
    };
    for(uint64_t first=0;first<active;){
      if(!work.take()||!add(report.tiles,1,err))return false;
      const auto count=active-first<width?active-first:width;
      for(uint64_t col=0;col<count;++col){
        uint64_t id=first+col;
        if(pattern.indexed){if(!work.take())return false;id=pattern.active[size_t(id)];}
        if(!work.take())return false;
        const auto* cls=source.observations().class_info(id);
        if(!work.take())return false;
        const auto* bound=context.row(id);
        if(!work.take())return false;
        const auto* open=profile.row(id);
        if(!cls||!bound||!open||!cls->weight||cls->reference>3||bound->class_id!=id||
           bound->representative_site!=cls->representative_site||bound->weight!=cls->weight||bound->reference!=cls->reference)
          return fail(err,errc::invalid_graph,id,"NNI global class/outside binding differs");
        if(!upward(source,tree,cls->representative_site,col,width,inside_.data(),memory_,work,report))return false;
        // A prescribed identity-only realization still reduces every inside
        // class against the exact fixed/free boundary below. No candidate
        // consumes the per-node outside planes in this route.
        if(candidates){
        cost_row root_fixed{},root_free{};
        if(!visit(work,report.node_class_cells))return false;
        for(unsigned state=0;state<4;++state)root_fixed.cost[state]=bound->incoming[state];
        if(!store_row(fixed_.data()+size_t(col),root_fixed,memory_,work,report)||
           !visit(work,report.node_class_cells)||!free_root(*open,root_free,work)||
           !store_row(free_.data()+size_t(col),root_free,memory_,work,report))return false;
        for(uint64_t node=1;node<nodes;++node){
          const auto parent=tree.nodes[size_t(node)].parent;uint64_t links[2];
          if(!children(tree,parent,links,err))return false;
          const auto sibling=links[0]==node?links[1]:links[0];
          cost_row fixed{},free{};
          if(!visit(work,report.node_class_cells)||
             !descend(fixed_.data()[size_t(parent*width+col)],inside_.data()[size_t(sibling*width+col)],fixed,work)||
             !store_row(fixed_.data()+size_t(node*width+col),fixed,memory_,work,report)||
             !visit(work,report.node_class_cells)||
             !descend(free_.data()[size_t(parent*width+col)],inside_.data()[size_t(sibling*width+col)],free,work)||
             !store_row(free_.data()+size_t(node*width+col),free,memory_,work,report))return false;
        }
        }
        uint64_t total{},ua{};
        if(!identity(inside_.data()[size_t(col)],*bound,*open,total,ua,work)||
           !accumulate(identity_total_,identity_ua_,total,ua))return false;
        for(size_t e=0;e<edges.size();++e){
          const auto child=edges[e].child,parent=tree.nodes[size_t(child)].parent;
          uint64_t lower[2],upper[2];
          if(!children(tree,child,lower,err)||!children(tree,parent,upper,err))return false;
          const auto sibling=upper[0]==child?upper[1]:upper[0];
          for(unsigned swap=0;swap<2;++swap){
            const auto high=lower[swap],low=lower[1-swap];
            if(!alternative(inside_.data()[size_t(high*width+col)],inside_.data()[size_t(sibling*width+col)],
                inside_.data()[size_t(low*width+col)],fixed_.data()[size_t(parent*width+col)],
                free_.data()[size_t(parent*width+col)],cls->weight,total,ua,work,report))return false;
            auto& subtotal=totals_.data()[2*e+swap];
            if(!accumulate(subtotal.total,subtotal.ua,total,ua))return false;
            if(first+col+1==active&&!add(report.candidates_completed,1,err))return false;
          }
        }
        if(!add(report.classes_completed,1,err))return false;
      }
      if(!work.take(0))return false;
      first+=count;
    }
    if(!work.take(0))return false;
    edge_count_=edges.size();ready_=true;return true;
  }();
  report.completed=completed;return completed;
}

uint64_t responses::candidate_total(uint64_t ordinal,uint64_t swap) const noexcept {
  return ready_&&ordinal<edge_count_&&swap<2?totals_.data()[size_t(ordinal*2+swap)].total:none;
}
uint64_t responses::candidate_ua(uint64_t ordinal,uint64_t swap) const noexcept {
  return ready_&&ordinal<edge_count_&&swap<2?totals_.data()[size_t(ordinal*2+swap)].ua:none;
}
} // namespace ogi_phylo::rs_local_nni_detail
