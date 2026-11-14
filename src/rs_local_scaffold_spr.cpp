#include "rs_local_scaffold_spr_internal.hpp"

namespace ogi_phylo::rs_local_scaffold_detail {
namespace {
using rs_context_detail::cost_row;
using rs_context_detail::meter;
using rs_context_detail::sum_cost;
bool increment(uint64_t& value,meter& work) noexcept {
  return checked_add(value,1,value)||fail(work.err,errc::overflow,value,"scaffold SPR completed objective count overflows");
}
bool boundary(const rs_context_row& fixed,const cost_row& free,cost_row& f,cost_row& g,
    memory_budget& scratch,meter& work) noexcept {
  for(unsigned a=0;a<4;++a){
    if(!work.take()||!attached(free,a,g.cost[a],work))return false;
    f.cost[a]=fixed.incoming[a];
  }
  scratch.note_copy(2*sizeof(cost_row));return true;
}
bool closed(const cost_row& inside,const cost_row& f,const cost_row& g,uint64_t baseline,uint64_t weight,
    score& aggregate,memory_budget& scratch,meter& work) noexcept {
  uint64_t fixed=none,open=none;
  for(unsigned a=0;a<4;++a){uint64_t x{},y{};
    if(!work.take(2)||!sum_cost(inside.cost[a],f.cost[a],x,work.err)||!sum_cost(inside.cost[a],g.cost[a],y,work.err))return false;
    if(x<fixed)fixed=x;
    if(y<open)open=y;
  }
  if(!weighted(fixed,open,baseline,weight,aggregate,work))return false;
  scratch.note_copy(sizeof(score));return true;
}
bool child_outside(const cost_row& sibling,const cost_row& f,const cost_row& g,
    cost_row& out_f,cost_row& out_g,memory_budget& scratch,meter& work) noexcept {
  uint64_t sibling_cost[4]{};
  for(unsigned a=0;a<4;++a)if(!attached(sibling,a,sibling_cost[a],work))return false;
  for(unsigned child=0;child<4;++child){uint64_t best_f=none,best_g=none;
    for(unsigned parent=0;parent<4;++parent){uint64_t x{},y{};
      if(!work.take(2)||!sum_cost(f.cost[parent],sibling_cost[parent],x,work.err)||
         !sum_cost(g.cost[parent],sibling_cost[parent],y,work.err)||
         !sum_cost(x,uint64_t(child!=parent),x,work.err)||!sum_cost(y,uint64_t(child!=parent),y,work.err))return false;
      if(x<best_f)best_f=x;
      if(y<best_g)best_g=y;
    }
    out_f.cost[child]=best_f;out_g.cost[child]=best_g;scratch.note_copy(2*sizeof(uint64_t));
  }
  return true;
}
}

bool evaluate_spr_cut(const rs_fold& source,const rs_context& context,
    const rs_local_endpoint_detail::context_profile& profile,ogi::span<const node> tree,
    const spr_geometry& geometry,ogi::span<const atom_response> responses,uint64_t classes,
    uint64_t cut,ogi::span<const uint64_t> targets,bool include_identity,buffer<score>& totals,
    score& identity,spr_cut_metrics& report,memory_budget& scratch,meter& work,const spr_pair_sink* observations) noexcept {
  report={};identity={};totals.clear();uint64_t atom_count{},response_count{};
  if(!classes||classes!=source.observations().class_count()||!tree.size()||!tree.data||
     tree.size()%2!=1||!geometry.matches(tree)||geometry.order.size()!=tree.size()||
     geometry.enter.size()!=tree.size()||geometry.leave.size()!=tree.size()||!cut||cut>=tree.size()||
     targets.size()>tree.size()||(targets.size()&&!targets.data)||!profile.matches(context))
    return fail(work.err,errc::invalid_graph,cut,"scaffold SPR numerical lease differs from its current geometry");
  atom_count=tree.size()/2+1;
  if(!checked_mul(atom_count,classes,response_count)||response_count!=responses.size()||!responses.data)
    return fail(work.err,errc::invalid_graph,classes,"scaffold SPR complete atom responses are unavailable");
  buffer<uint8_t> target_seen{scratch,true};
  if(!work.take()||!target_seen.resize(tree.size(),work.err))return false;
  for(size_t id=0;id<tree.size();++id){
    if(!work.take())return false;
    target_seen[id]=0;scratch.note_copy(sizeof(uint8_t));
  }
  for(const auto target:targets){
    if(!work.take())return false;
    if(!geometry.legal(cut,target))return fail(work.err,errc::invalid_graph,target,"scaffold SPR target is not a protected residual graft");
    if(target_seen[size_t(target)])return fail(work.err,errc::invalid_graph,target,"scaffold SPR target repeats");
    if(!work.take())return false;
    target_seen[size_t(target)]=1;scratch.note_copy(sizeof(uint8_t));
  }
  const auto suppressed=tree[size_t(cut)].parent;
  if(suppressed>=tree.size())return fail(work.err,errc::invalid_graph,cut,"scaffold SPR cut parent is invalid");
  const auto& p=tree[size_t(suppressed)];const auto bridge=p.left==cut?p.right:p.left,grand=p.parent;
  if(bridge>=tree.size())return fail(work.err,errc::invalid_graph,cut,"scaffold SPR bridge is unavailable");
  const auto root=suppressed==0?bridge:uint64_t{0};
  const auto residual=[&](uint64_t id) noexcept {
    return id!=suppressed&&!(geometry.enter[size_t(cut)]<=geometry.enter[size_t(id)]&&
      geometry.enter[size_t(id)]<geometry.leave[size_t(cut)]);
  };
  const auto child=[&](uint64_t id) noexcept {return id==suppressed?bridge:id;};
  buffer<cost_row> original{scratch,true},inside{scratch,true},fixed{scratch,true},open{scratch,true};
  if(!work.take()||!totals.resize(targets.size(),work.err)||!original.resize(tree.size(),work.err)||
     !inside.resize(tree.size(),work.err)||!fixed.resize(tree.size(),work.err)||!open.resize(tree.size(),work.err))return false;
  for(uint64_t cls=0;cls<classes;++cls){
    if(!work.take())return false;
    const auto* bound=context.row(cls);const auto* free=profile.row(cls);
    const auto* info=source.observations().class_info(cls);
    if(!bound||!free||!info||bound->class_id!=cls||bound->weight!=info->weight||bound->reference!=info->reference)
      return fail(work.err,errc::invalid_graph,cls,"scaffold SPR global pattern identity differs");
    uint64_t baseline{};
    for(size_t at=geometry.order.size();at-- >0;){
      if(!work.take())return false;
      const auto id=geometry.order[at];const auto& row=tree[size_t(id)];auto& out=original[size_t(id)];
      if(row.atom!=none){
        const auto& response=responses[size_t(row.atom*classes+cls)];
        if(response.baseline==none||!checked_add(baseline,response.baseline,baseline))
          return fail(work.err,errc::overflow,row.atom,"scaffold SPR atom baseline overflows");
        for(unsigned a=0;a<4;++a){
          if(!work.take())return false;
          const auto value=response.cost[a];
          if(value>2&&value!=255)return fail(work.err,errc::invalid_graph,row.atom,"scaffold SPR normalized atom response is invalid");
          out.cost[a]=value==255?none:uint64_t(value);
        }
      }else if(!joined(original[size_t(row.left)],original[size_t(row.right)],out,work))return false;
      scratch.note_copy(sizeof(cost_row));
    }
    cost_row root_f{},root_g{};
    if(!boundary(*bound,*free,root_f,root_g,scratch,work))return false;
    if(include_identity){
      if(!closed(original[0],root_f,root_g,baseline,info->weight,identity,scratch,work))return false;
      if(cls+1==classes&&!increment(report.completed_objectives,work))return false;
    }
    // Suppress the parent and rebuild the residual raw inside rows once. The
    // normalized atom baselines stay outside these rows and enter closure once.
    for(size_t at=geometry.order.size();at-- >0;){
      if(!work.take())return false;
      const auto id=geometry.order[at];if(!residual(id))continue;
      const auto& row=tree[size_t(id)];auto& out=inside[size_t(id)];
      if(row.atom!=none){
        if(!work.take(4))return false;
        out=original[size_t(id)];
      }else{
        const auto a=child(row.left),b=child(row.right);
        if(!residual(a)||!residual(b)||!joined(inside[size_t(a)],inside[size_t(b)],out,work))
          return work.err.code!=errc::none?false:fail(work.err,errc::invalid_graph,id,"scaffold SPR residual inside ownership differs");
      }
      scratch.note_copy(sizeof(cost_row));
    }
    // F/G include the incoming edge at each residual root state. At a target,
    // that same edge belongs to the new graft parent, so it is used once.
    for(const auto id:geometry.order){
      if(!work.take())return false;
      if(!residual(id))continue;
      if(id==root){
        if(!work.take(8))return false;
        fixed[size_t(id)]=root_f;open[size_t(id)]=root_g;scratch.note_copy(2*sizeof(cost_row));
      }else{
        auto parent=tree[size_t(id)].parent;if(parent==suppressed)parent=grand;
        if(parent>=tree.size()||!residual(parent))return fail(work.err,errc::invalid_graph,id,"scaffold SPR residual parent is unavailable");
        const auto& row=tree[size_t(parent)];const auto a=child(row.left),b=child(row.right);
        if(a==b||(a!=id&&b!=id))return fail(work.err,errc::invalid_graph,id,"scaffold SPR residual edge differs");
        const auto other=a==id?b:a;
        if(!residual(other)||!child_outside(inside[size_t(other)],fixed[size_t(parent)],open[size_t(parent)],
            fixed[size_t(id)],open[size_t(id)],scratch,work))
          return work.err.code!=errc::none?false:fail(work.err,errc::invalid_graph,id,"scaffold SPR outside sibling is unavailable");
      }
    }
    uint64_t pruned[4]{};
    for(unsigned a=0;a<4;++a)if(!attached(original[size_t(cut)],a,pruned[a],work))return false;
    for(size_t at=0;at<targets.size();++at){
      if(!work.take())return false;
      const auto target=targets[at];uint64_t best_f=none,best_g=none;
      for(unsigned a=0;a<4;++a){uint64_t attached_target{},pair{},f{},g{};
        if(!attached(inside[size_t(target)],a,attached_target,work)||!work.take(3)||
           !sum_cost(pruned[a],attached_target,pair,work.err)||!sum_cost(pair,fixed[size_t(target)].cost[a],f,work.err)||
           !sum_cost(pair,open[size_t(target)].cost[a],g,work.err))return false;
        if(f<best_f)best_f=f;
        if(g<best_g)best_g=g;
      }
      if(!weighted(best_f,best_g,baseline,info->weight,totals[at],work))return false;
      scratch.note_copy(sizeof(score));
      if(cls+1==classes){
        if(!increment(report.completed_pairs,work)||!increment(report.completed_objectives,work))return false;
        if(observations&&observations->completed&&
           !observations->completed(observations->context,cut,target,totals[at],work))return false;
      }
    }
  }
  return work.take(0);
}
}
