#include <ogi_phylo/rs_local_spr.hpp>
#include "rs_context_internal.hpp"
#include "rs_context_owner.hpp"
#include "rs_fold_internal.hpp"
#include "rs_spr_internal.hpp"
#include "rs_envelope_internal.hpp"

namespace ogi_phylo {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
using rs_context_detail::cost_row;
using rs_context_detail::meter;
using rs_context_detail::sum_cost;
bool add(uint64_t& value,uint64_t amount,error& err) noexcept {
  uint64_t next{};
  if(!checked_add(value,amount,next))return fail(err,errc::overflow,0,"RS local SPR counter overflows");
  value=next;return true;
}
rs_status failure(const error& err) noexcept {
  return err.code==errc::resource_limit?rs_status::incomplete:
    err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
}
// Full four-state attached responses. No local-node bound, packing or
// argmin-only representation is imposed on these contextual state costs.
bool combine(const cost_row& left,const cost_row& right,cost_row& out,meter& work) noexcept {
  uint64_t inside[4]{};
  for(unsigned t=0;t<4;++t){
    if(!work.take()||!sum_cost(left.cost[t],right.cost[t],inside[t],work.err))return false;
  }
  for(unsigned a=0;a<4;++a){
    auto best=none;
    for(unsigned t=0;t<4;++t){
      uint64_t value{};
      if(!work.take()||!sum_cost(inside[t],uint64_t(a!=t),value,work.err))return false;
      if(value<best)best=value;
    }
    if(best==none)return fail(work.err,errc::invalid_graph,0,"RS local SPR response has no finite state");
    out.cost[a]=best;
  }
  return true;
}
}

struct rs_local_spr::state {
  memory_budget* owner{};memory_budget* scratch{};
  rs_context context{};
  rs_context_detail::fixed_tree tree;
  buffer<uint64_t> order,enter,leave,subtree,path;
  buffer<uint8_t> patched;
  buffer<rs_context_detail::message> compact;
  buffer<cost_row> raw,frozen,prune;
  buffer<uint64_t> targets,totals;
  rs_local_spr_preparation_metrics metrics{};
  bool ready{};
  explicit state(memory_budget& owned,memory_budget& work) noexcept
    :owner{&owned},scratch{&work},tree{owned},order{owned},enter{owned},leave{owned},subtree{owned},path{work,true},
     patched{work,true},compact{work,true},raw{work,true},frozen{work,true},prune{work,true},
     targets{work,true},totals{work,true}{}
  uint64_t lookup(uint64_t source) const noexcept {
    size_t lo{},hi=order.size();
    while(lo<hi){const auto mid=lo+(hi-lo)/2;
      if(tree.nodes[size_t(order[mid])].source<source)lo=mid+1;else hi=mid;
    }
    return lo<order.size()&&tree.nodes[size_t(order[lo])].source==source?order[lo]:none;
  }
  uint64_t sibling(uint64_t cut) const noexcept {
    const auto parent=tree.nodes[size_t(cut)].parent;
    const auto& p=tree.nodes[size_t(parent)];
    const auto left=tree.children[size_t(p.children_begin)],right=tree.children[size_t(p.children_begin+1)];
    return left==cut?right:left;
  }
  bool legal(uint64_t cut,uint64_t target) const noexcept {
    return cut&&cut<tree.nodes.size()&&target<tree.nodes.size()&&
      target!=tree.nodes[size_t(cut)].parent&&target!=sibling(cut)&&
      !(enter[size_t(cut)]<=enter[size_t(target)]&&enter[size_t(target)]<leave[size_t(cut)]);
  }
  bool sort_order(meter& work) noexcept {
    const auto greater=[&](size_t a,size_t b) noexcept {return tree.nodes[size_t(order[a])].source>tree.nodes[size_t(order[b])].source;};
    const auto sift=[&](size_t root,size_t end) noexcept {
      while(root<end/2){
        auto child=2*root+1;
        if(child+1<end){if(!work.take())return false;if(greater(child+1,child))++child;}
        if(!work.take())return false;
        if(!greater(child,root))break;
        const auto saved=order[root];order[root]=order[child];order[child]=saved;root=child;
        owner->note_copy(2*sizeof(uint64_t));
      }
      return true;
    };
    for(size_t i=order.size()/2;i-- >0;)if(!sift(i,order.size()))return false;
    for(size_t end=order.size();end>1;--end){
      if(!work.take())return false;
      const auto saved=order[0];order[0]=order[end-1];order[end-1]=saved;
      owner->note_copy(2*sizeof(uint64_t));
      if(!sift(0,end-1))return false;
    }
    return true;
  }
  bool select_cut(uint64_t cut,meter& work) noexcept {
    path.clear();
    for(auto& flag:patched){if(!work.take())return false;flag=0;}
    auto ancestor=tree.nodes[size_t(tree.nodes[size_t(cut)].parent)].parent;
    while(ancestor!=none){
      if(!work.take())return false;
      if(ancestor>=tree.nodes.size()||path.size()>=tree.nodes.size())
        return fail(work.err,errc::invalid_graph,cut,"RS local SPR ancestor path is invalid");
      if(!path.push(ancestor,work.err))return false;
      scratch->note_copy(sizeof(uint64_t));
      patched[size_t(ancestor)]=1;ancestor=tree.nodes[size_t(ancestor)].parent;
    }
    return true;
  }
  const cost_row& residual(uint64_t local,uint64_t column) const noexcept {
    return patched[size_t(local)]?prune[size_t(local*metrics.tile_classes+column)]:
      frozen[size_t(local*metrics.tile_classes+column)];
  }
  bool tile(uint64_t cut,uint64_t first,uint64_t columns,meter& work,rs_local_spr_score_metrics& report) noexcept {
    const auto* source=context.carrier_view(work.err);if(!source)return false;
    if(!rs_context_detail::inside_tile(*source,source->observations(),tree,first,columns,metrics.tile_classes,
        compact,raw,work,report.frozen_cells))return false;
    // Existing fixed-inside leaves calculate exact unit-edge responses. Expand
    // those into four full-width costs; outside rows are never compressed.
    for(size_t id=0;id<tree.nodes.size();++id)for(uint64_t col=0;col<columns;++col){
      const auto& message=compact[size_t(id*metrics.tile_classes+col)];
      if(!message.states||message.states>15||message.minimum==none)
        return fail(work.err,errc::invalid_graph,id,"RS local SPR frozen inside response is invalid");
      auto& row=frozen[size_t(id*metrics.tile_classes+col)];
      for(unsigned a=0;a<4;++a)
        if(!work.take()||!sum_cost(message.minimum,uint64_t(!(message.states&(1u<<a))),row.cost[a],work.err))return false;
    }
    const auto suppressed=tree.nodes[size_t(cut)].parent,bridge=sibling(cut);
    // Only the suppressed parent's proper ancestors change after pruning.
    // Every other local response is read directly from the frozen tile.
    for(auto ancestor:path){
      const auto& node=tree.nodes[size_t(ancestor)];
      auto a=tree.children[size_t(node.children_begin)],b=tree.children[size_t(node.children_begin+1)];
      if(a==suppressed)a=bridge;
      if(b==suppressed)b=bridge;
      for(uint64_t col=0;col<columns;++col){
        if(!work.take()||!add(report.patched_cells,1,work.err)||
           !add(report.reused_rows,uint64_t(!patched[size_t(a)])+uint64_t(!patched[size_t(b)]),work.err)||
           !combine(residual(a,col),residual(b,col),prune[size_t(ancestor*metrics.tile_classes+col)],work))return false;
      }
    }
    ++report.tiles;return work.take(0);
  }
  bool target_cost(uint64_t cut,uint64_t target,uint64_t first,uint64_t col,
      uint64_t& weighted,meter& work,rs_local_spr_score_metrics& report) noexcept {
    const auto suppressed=tree.nodes[size_t(cut)].parent,bridge=sibling(cut);
    const auto grand=tree.nodes[size_t(suppressed)].parent;
    const auto parent=[&](uint64_t id) noexcept {
      const auto p=tree.nodes[size_t(id)].parent;return p==suppressed?grand:p;
    };
    cost_row carried{};
    if(!work.take()||!add(report.patched_cells,1,work.err)||!add(report.reused_rows,2,work.err)||
       !combine(frozen[size_t(cut*metrics.tile_classes+col)],residual(target,col),carried,work))return false;
    auto child=target,ancestor=parent(target);uint64_t depth{};
    while(ancestor!=none){
      if(!work.take())return false;
      if(ancestor>=tree.nodes.size()||++depth>tree.nodes.size())
        return fail(work.err,errc::invalid_graph,target,"RS local SPR graft path is invalid");
      const auto& node=tree.nodes[size_t(ancestor)];
      auto a=tree.children[size_t(node.children_begin)],b=tree.children[size_t(node.children_begin+1)];
      if(a==suppressed)a=bridge;
      if(b==suppressed)b=bridge;
      if(a!=child&&b!=child)return fail(work.err,errc::invalid_graph,target,"RS local SPR graft is not on the residual path");
      const auto other=a==child?b:a;cost_row next{};
      if(!add(report.patched_cells,1,work.err)||!add(report.reused_rows,1,work.err)||
         !combine(carried,residual(other,col),next,work))return false;
      carried=next;child=ancestor;ancestor=parent(ancestor);
    }
    const auto* row=context.row(first+col);if(!row)return fail(work.err,errc::invalid_graph,first+col,"RS local SPR context row is unavailable");
    // carried includes the part's incoming unit edge, so join against O at
    // its parent state. Every full outside cost and its weighted baseline is
    // retained, including the root's fixed-reference 0/INF boundary.
    auto best=none;
    for(unsigned a=0;a<4;++a){
      uint64_t value{};
      if(!work.take()||!sum_cost(carried.cost[a],row->outside[a],value,work.err))return false;
      if(value<best)best=value;
    }
    if(best==none)return fail(work.err,errc::invalid_graph,first+col,"RS local SPR contextual candidate is infeasible");
    if(!checked_mul(best,row->weight,weighted))return fail(work.err,errc::overflow,first+col,"RS local SPR weighted score overflows");
    return true;
  }
};

rs_local_spr::~rs_local_spr(){if(data_){data_->~state();memory_->deallocate(data_);}}
bool rs_local_spr::usable() const noexcept{return data_&&data_->ready;}
bool rs_local_spr::inspect(rs_local_spr_preparation_metrics& report,error& err) const noexcept {
  report={};err={};if(!usable())return fail(err,errc::invalid_graph,0,"RS local SPR problem is unavailable");
  report=data_->metrics;return true;
}
bool rs_local_spr::initialize(const rs_context& context,memory_budget& owner,memory_budget& scratch,
    rs_local_spr_limits limits,rs_local_spr_preparation_metrics& report,error& err) noexcept {
  report={};err={};
  if(attempted_){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS local SPR initialized twice");}
  attempted_=true;meter work{limits.kernel,report.work,report.cancelled,err};
  const auto owned_copies=owner.tracked_copy_bytes(),scratch_copies=scratch.tracked_copy_bytes(),scratch_begin=scratch.current();
  const bool prepared=[&]() noexcept {
    if(!work.take())return false;
    if(!context.usable())return fail(err,errc::invalid_graph,0,"RS local SPR needs a ready context");
    const auto* source=context.carrier_view(err);if(!source)return false;
    if(&owner==&scratch||&owner==context.data_->memory||&scratch==context.data_->memory||
       &owner==source->storage_->memory_||&scratch==source->storage_->memory_||
       &owner==source->storage_->observation_owner_->memory_||&scratch==source->storage_->observation_owner_->memory_)
      return fail(err,errc::invalid_graph,0,"RS local SPR needs distinct owner/scratch/source/context budgets");
    if(!limits.kernel.tile_classes||limits.kernel.tile_classes>64)
      return fail(err,errc::invalid_graph,limits.kernel.tile_classes,"RS local SPR tile width must be 1..64");
    const auto& original=context.data_->metrics;
    report.anchor_cut=original.cut;report.classes=original.classes;report.sites=original.sites;report.leaves=original.part_leaves;
    if(report.classes>limits.kernel.max_classes)return fail(err,errc::resource_limit,report.classes,"RS local SPR class limit reached");
    uint64_t binary_nodes{};
    if(!report.leaves||!checked_mul(report.leaves,2,binary_nodes))
      return fail(err,errc::overflow,report.leaves,"RS local SPR binary local extent overflows");
    --binary_nodes;
    if(binary_nodes>limits.max_nodes)return fail(err,errc::resource_limit,binary_nodes,"RS local SPR local-node limit reached");
    auto* allocation=owner.allocate(sizeof(state),err);if(!allocation)return false;
    memory_=&owner;data_=::new(allocation) state{owner,scratch};
    if(!data_->context.share_ready_from(context,err)||
       !rs_context_detail::prepare_tree(*source,original.cut,original.cut,data_->tree,work))return false;
    auto& s=*data_;const auto n=s.tree.nodes.size();report.nodes=n;
    uint64_t node_copies{},index_copies{},member_copies{};
    if(!checked_mul(n,sizeof(rs_context_detail::fixed_node),node_copies)||
       !checked_mul(s.tree.children.size(),sizeof(uint64_t),index_copies)||
       !checked_mul(s.tree.members.size(),sizeof(uint64_t),member_copies)||
       !checked_add(node_copies,index_copies,node_copies)||!checked_add(node_copies,member_copies,node_copies))
      return fail(err,errc::overflow,0,"RS local SPR compiled snapshot size overflows");
    owner.note_copy(node_copies);
    if(n>limits.max_nodes)return fail(err,errc::resource_limit,n,"RS local SPR local-node limit reached");
    if(!n||!report.classes)return fail(err,errc::invalid_graph,0,"RS local SPR empty local problem");
    if(!s.order.resize(n,err)||!s.enter.resize(n,err)||!s.leave.resize(n,err)||!s.subtree.resize(n,err))return false;
    for(size_t id=n;id-- >0;){
      if(!work.take())return false;
      const auto& node=s.tree.nodes[id];
      if(node.logical_leaf==none&&node.child_count!=2)
        return fail(err,errc::unsupported,node.source,"RS local SPR requires fixed binary local topology");
      uint64_t count=1;s.order[id]=id;
      for(uint64_t c=0;c<node.child_count;++c){
        if(!work.take())return false;
        if(!checked_add(count,s.subtree[size_t(s.tree.children[size_t(node.children_begin+c)])],count))
          return fail(err,errc::overflow,id,"RS local SPR subtree size overflows");
      }
      s.subtree[id]=count;
      if(id){
        if(count>n||n-count<2)return fail(err,errc::invalid_graph,id,"RS local SPR cut geometry is invalid");
        if(!add(report.cuts,1,err)||!add(report.moves,n-count-2,err))return false;
      }
    }
    if(report.moves>limits.max_moves)return fail(err,errc::resource_limit,report.moves,"RS local SPR neighborhood admission limit reached");
    if(!s.sort_order(work))return false;
    struct frame {uint64_t node{},next{};};buffer<frame> stack{owner,true};
    if(!stack.reserve(n,err)||!stack.push({0,0},err))return false;
    uint64_t tick{};s.enter[0]=tick++;
    while(!stack.empty()){
      if(!work.take())return false;
      auto& top=stack[stack.size()-1];const auto& node=s.tree.nodes[size_t(top.node)];
      if(top.next<node.child_count){const auto child=s.tree.children[size_t(node.children_begin+top.next++)];
        s.enter[size_t(child)]=tick++;if(!stack.push({child,0},err))return false;
      }else{s.leave[size_t(top.node)]=tick;stack.pop();}
    }
    report.tile_classes=report.classes<limits.kernel.tile_classes?report.classes:limits.kernel.tile_classes;
    uint64_t cells{};
    if(!checked_mul(n,report.tile_classes,cells)||cells>__SIZE_MAX__)
      return fail(err,errc::overflow,0,"RS local SPR tile extent overflows");
    if(!s.path.reserve(n,err)||!s.patched.resize(n,err)||!s.targets.resize(n,err)||!s.totals.resize(n,err)||
       !s.compact.resize(size_t(cells),err)||!s.raw.resize(size_t(report.tile_classes),err)||
       !s.frozen.resize(size_t(cells),err)||!s.prune.resize(size_t(cells),err))return false;
    uint64_t explicit_copies{};
    if(!checked_mul(n,4*sizeof(uint64_t),explicit_copies))return fail(err,errc::overflow,0,"RS local SPR copy count overflows");
    owner.note_copy(explicit_copies);report.scratch_bytes=scratch.current()-scratch_begin;
    if(!work.take(0))return false;
    report.prepared=true;report.status=rs_status::ready;s.metrics=report;s.ready=true;return true;
  }();
  if(!prepared&&data_){data_->~state();owner.deallocate(data_);data_=nullptr;}
  if(!checked_add(owner.tracked_copy_bytes()-owned_copies,scratch.tracked_copy_bytes()-scratch_copies,report.copy_bytes)){
    if(data_){data_->~state();owner.deallocate(data_);data_=nullptr;}
    report.prepared=false;report.status=rs_status::invalid;return fail(err,errc::overflow,0,"RS local SPR preparation copy count overflows");
  }
  report.prepared=prepared;report.status=prepared?rs_status::ready:failure(err);
  if(prepared)data_->metrics=report;
  return prepared;
}
bool rs_local_spr::pair_at(uint64_t ordinal,rs_local_spr_pair& out,error& err) const noexcept {
  err={};
  if(!usable()||ordinal>=data_->metrics.moves)return fail(err,errc::invalid_graph,ordinal,"RS local SPR pair ordinal is unavailable");
  const auto& s=*data_;const auto n=s.tree.nodes.size();
  for(auto cut:s.order){
    if(!cut)continue;
    const auto count=n-s.subtree[size_t(cut)]-2;
    if(ordinal>=count){ordinal-=count;continue;}
    for(auto target:s.order)if(s.legal(cut,target)){
      if(!ordinal){out={s.tree.nodes[size_t(cut)].source,s.tree.nodes[size_t(target)].source};return true;}
      --ordinal;
    }
    break;
  }
  return fail(err,errc::invalid_graph,ordinal,"RS local SPR pair enumeration disagrees");
}
bool rs_local_spr::score_pair(rs_local_spr_pair pair,rs_context_limits limits,
    rs_local_spr_score_metrics& report,error& err) noexcept {
  report={};report.pair=pair;err={};
  if(!usable()){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS local SPR problem is unavailable");}
  auto& s=*data_;meter work{limits,report.work,report.cancelled,err};
  const bool completed=[&]() noexcept {
    if(!work.take())return false;
    const auto width=limits.tile_classes<s.metrics.classes?limits.tile_classes:s.metrics.classes;
    if(!limits.tile_classes||limits.tile_classes>64||width>s.metrics.tile_classes)
      return fail(err,errc::invalid_graph,limits.tile_classes,"RS local SPR query exceeds prepared tile width");
    if(s.metrics.classes>limits.max_classes)return fail(err,errc::resource_limit,s.metrics.classes,"RS local SPR query class limit reached");
    const auto cut=s.lookup(pair.cut),target=s.lookup(pair.target);
    if(cut==none||target==none||!s.legal(cut,target))return fail(err,errc::invalid_graph,pair.cut,"RS local SPR pair is not legal in this local domain");
    if(!s.select_cut(cut,work))return false;
    uint64_t total{};
    for(uint64_t first=0;first<s.metrics.classes;){
      const auto remaining=s.metrics.classes-first,columns=remaining<limits.tile_classes?remaining:limits.tile_classes;
      if(!s.tile(cut,first,columns,work,report))return false;
      for(uint64_t col=0;col<columns;++col){uint64_t weighted{};
        if(!s.target_cost(cut,target,first,col,weighted,work,report))return false;
        if(!checked_add(total,weighted,total))return fail(err,errc::overflow,first+col,"RS local SPR accumulated weighted score overflows");
      }
      first+=columns;report.classes_completed=first;
    }
    if(!work.take(0))return false;
    report.contextual_total=total;return true;
  }();
  report.completed=completed;report.status=completed?rs_status::complete:failure(err);return completed;
}

rs_local_spr_outcome rs_local_spr::sweep(rs_fold& destination,const load_options& output,
    rs_local_spr_limits limits,rs_local_spr_metrics& report,error& err) noexcept {
  report={};err={};
  if(!usable()||destination.attempted_){
    fail(err,errc::invalid_graph,0,"RS local SPR sweep needs a ready problem and fresh output");return report.outcome;
  }
  auto& s=*data_;const auto* source=s.context.carrier_view(err);if(!source)return report.outcome;
  if(!output.memory||output.memory==s.owner||output.memory==s.scratch||output.memory==s.context.data_->memory||
     output.memory==source->storage_->memory_||output.memory==source->storage_->observation_owner_->memory_){
    fail(err,errc::invalid_graph,0,"RS local SPR publication needs a distinct output budget");return report.outcome;
  }
  meter work{limits.kernel,report.work,report.cancelled,err};uint64_t best{};
  uint64_t chosen_cut=none,chosen_target=none;
  bool seed_verified{};
  const auto retain_seed=[&]() noexcept {
    if(!seed_verified||!destination.share_from(*source,err))return rs_local_spr_outcome::unavailable;
    report.selected={};report.score=report.seed_verification.score;report.ua_score=report.seed_verification.ua_score;
    report.verification=report.seed_verification;
    report.retained=report.retained_is_seed=true;report.improved=false;
    report.outcome=rs_local_spr_outcome::retained_incomplete;return report.outcome;
  };
  const auto stopped=[&]() noexcept {
    if(err.code!=errc::resource_limit)return rs_local_spr_outcome::unavailable;
    report.stop_error=err;err={};return retain_seed();
  };
  const bool searched=[&]() noexcept {
    if(!work.take())return false;
    const auto width=limits.kernel.tile_classes<s.metrics.classes?limits.kernel.tile_classes:s.metrics.classes;
    if(!limits.kernel.tile_classes||limits.kernel.tile_classes>64||width>s.metrics.tile_classes)
      return fail(err,errc::invalid_graph,limits.kernel.tile_classes,"RS local SPR sweep exceeds prepared tile width");
    if(s.metrics.classes>limits.kernel.max_classes||s.metrics.nodes>limits.max_nodes||s.metrics.moves>limits.max_moves)
      return fail(err,errc::resource_limit,s.metrics.moves,"RS local SPR sweep admission limit reached");
    report.prepared=true;
    const bool seeded=source->score({limits.kernel.work.max_work-report.work},report.seed_verification,err,s.scratch);
    report.seed_work=report.seed_verification.work;
    if(!add(report.work,report.seed_work,err)||!seeded)return false;
    const auto& context=s.context.data_->metrics;
    if(report.seed_verification.score!=context.identity_total||report.seed_verification.ua_score!=context.baseline_ua)
      return fail(err,errc::invalid_graph,0,"RS local SPR seed differs from its frozen exact context");
    seed_verified=true;best=report.seed_verification.score;
    if(!work.take(0))return false;
    const auto search_begin=report.work;
    const bool complete=[&]() noexcept {
      for(auto cut:s.order){
        if(!work.take())return false;
        if(!cut)continue;
        const auto count=s.tree.nodes.size()-s.subtree[size_t(cut)]-2;
        if(!count){if(!add(report.cuts_completed,1,err))return false;continue;}
        if(report.moves_scored>=limits.max_trials)
          return fail(err,errc::resource_limit,report.moves_scored,"RS local SPR trial limit reached");
        const auto remaining=limits.max_trials-report.moves_scored;
        const auto admitted=count<remaining?count:remaining;
        uint64_t used{};
        for(auto target:s.order){
          if(!work.take())return false;
          if(s.legal(cut,target)&&used<admitted){s.targets[size_t(used)]=target;s.totals[size_t(used++)]=0;s.scratch->note_copy(sizeof(uint64_t));}
        }
        if(used!=admitted)return fail(err,errc::invalid_graph,cut,"RS local SPR target count disagrees");
        if(!s.select_cut(cut,work))return false;
        rs_local_spr_score_metrics phase{};meter phase_work{limits.kernel,report.work,report.cancelled,err};
        const bool scored=[&]() noexcept {
          for(uint64_t first=0;first<s.metrics.classes;){
            const auto left=s.metrics.classes-first,columns=left<limits.kernel.tile_classes?left:limits.kernel.tile_classes;
            if(!s.tile(cut,first,columns,phase_work,phase))return false;
            for(uint64_t target=0;target<used;++target)for(uint64_t col=0;col<columns;++col){
              uint64_t weighted{};
              if(!s.target_cost(cut,s.targets[size_t(target)],first,col,weighted,phase_work,phase))return false;
              if(!checked_add(s.totals[size_t(target)],weighted,s.totals[size_t(target)]))
                return fail(err,errc::overflow,first+col,"RS local SPR target total overflows");
            }
            first+=columns;
          }
          return phase_work.take(0);
        }();
        if(!add(report.tiles,phase.tiles,err)||!add(report.frozen_cells,phase.frozen_cells,err)||
           !add(report.patched_cells,phase.patched_cells,err)||!add(report.reused_rows,phase.reused_rows,err)||!scored)return false;
        if(!add(report.moves_scored,used,err))return false;
        for(uint64_t target=0;target<used;++target){
          if(!work.take())return false;
          if(s.totals[size_t(target)]<best){best=s.totals[size_t(target)];chosen_cut=s.tree.nodes[size_t(cut)].source;
            chosen_target=s.tree.nodes[size_t(s.targets[size_t(target)])].source;}
        }
        if(used<count)return fail(err,errc::resource_limit,report.moves_scored,"RS local SPR trial limit reached within a cut");
        if(!add(report.cuts_completed,1,err))return false;
      }
      if(report.moves_scored!=s.metrics.moves||report.cuts_completed!=s.metrics.cuts)
        return fail(err,errc::invalid_graph,0,"RS local SPR complete neighborhood coverage disagrees");
      return work.take(0);
    }();
    report.search_work=report.work-search_begin;return complete;
  }();
  if(!searched)return stopped();
  report.selected={chosen_cut,chosen_target};report.no_eligible=!s.metrics.moves;
  if(chosen_cut==none){
    if(!destination.share_from(*source,err))return report.outcome;
    report.verification=report.seed_verification;report.score=report.seed_verification.score;report.ua_score=report.seed_verification.ua_score;
    report.retained=report.retained_is_seed=report.completed=true;report.outcome=rs_local_spr_outcome::complete;return report.outcome;
  }
  // Inner trials retain no whole candidate. Construct one whole witness only
  // after the complete local sweep selects its strict terminal winner.
  const bool published=[&]() noexcept {
    rs_fold selected{};rs_joint_metrics emitted{};
    rs_materialize_detail::tree local{*s.scratch},whole_selected{*s.scratch};
    rs_context_detail::fixed_tree whole{*s.scratch};
    struct queued {uint64_t id{};bool local{};};buffer<queued> queue{*s.scratch,true};
    const auto emit_begin=report.work;
    const bool materialized=[&]() noexcept {
      if(!rs_spr_detail::snapshot(s.tree,chosen_cut,chosen_target,local,*s.scratch,work)||
         !rs_context_detail::prepare_tree(*source,source->root(),source->root(),whole,work)||
         !queue.push({0,false},err))return false;
      s.scratch->note_copy(sizeof(queued));
      uint64_t replacements{};
      for(size_t id=0;id<queue.size();++id){
        if(!work.take())return false;
        auto current=queue[id];
        if(!current.local&&whole.nodes[size_t(current.id)].source==s.metrics.anchor_cut){current={0,true};++replacements;}
        rs_materialize_detail::node node{};node.children_begin=whole_selected.children.size();
        node.logical_leaf=current.local?local.nodes[size_t(current.id)].logical_leaf:whole.nodes[size_t(current.id)].logical_leaf;
        const auto child_count=current.local?local.nodes[size_t(current.id)].child_count:whole.nodes[size_t(current.id)].child_count;
        const auto children_begin=current.local?local.nodes[size_t(current.id)].children_begin:whole.nodes[size_t(current.id)].children_begin;
        for(uint64_t c=0;c<child_count;++c){
          if(!work.take())return false;
          const auto child=current.local?local.children[size_t(children_begin+c)]:whole.children[size_t(children_begin+c)];
          if(queue.size()>=whole.nodes.size())return fail(err,errc::invalid_graph,id,"RS local SPR whole splice exceeds carrier");
          const auto next=queue.size();
          if(!queue.push({child,current.local},err)||!whole_selected.children.push(next,err))return false;
          s.scratch->note_copy(sizeof(queued)+sizeof(uint64_t));
        }
        node.child_count=child_count;if(!whole_selected.nodes.push(node,err))return false;
        s.scratch->note_copy(sizeof(node));
      }
      if(replacements!=1||whole_selected.nodes.size()!=whole.nodes.size())
        return fail(err,errc::invalid_graph,replacements,"RS local SPR whole splice did not replace exactly one local clade");
      rs_envelope_limits emission{.work=limits.kernel.work,.max_classes=limits.kernel.max_classes,
        .tile_classes=limits.kernel.tile_classes,.cancellation=limits.kernel.cancellation,.retain_rows=false};
      rs_envelope_detail::meter emit_work{emission,report.work,report.cancelled,err};
      return selected.emit_fixed_tree(*source,whole_selected,output,*s.scratch,emit_work,emitted,rs_normalization::explicit_binary,err);
    }();
    report.emit_work=report.work-emit_begin;report.materialized_nodes=emitted.materialized_nodes;report.topology_copy_bytes=emitted.topology_copy_bytes;
    if(!materialized||!work.take(0))return false;
    const bool verified=selected.score({limits.kernel.work.max_work-report.work},report.verification,err,s.scratch);
    report.verification_work=report.verification.work;
    if(!add(report.work,report.verification_work,err)||!verified||!work.take(0))return false;
    if(report.verification.score!=best)return fail(err,errc::invalid_graph,0,"RS local SPR terminal whole TOTAL differs from contextual score");
    if(!destination.share_from(selected,err))return false;
    report.score=report.verification.score;report.ua_score=report.verification.ua_score;
    report.retained=report.completed=report.improved=true;report.outcome=rs_local_spr_outcome::complete;return true;
  }();
  if(!published)return stopped();
  return report.outcome;
}
} // namespace ogi_phylo
