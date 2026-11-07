#include <ogi_phylo/rs_spr.hpp>
#include "rs_spr_internal.hpp"
#include "rs_spr_session_internal.hpp"
#include "rs_spr_execution_internal.hpp"
#include "rs_fold_internal.hpp"
#include "rs_envelope_internal.hpp"
#include "rs_attached_minimum.hpp"

namespace ogi_phylo {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
using rs_context_detail::fixed_tree;
using rs_context_detail::message;
using rs_context_detail::cost_row;
using rs_context_detail::meter;
bool add_count(uint64_t& value,uint64_t count,error& err) noexcept {
  uint64_t next{};
  if(!checked_add(value,count,next))return fail(err,errc::overflow,0,"RS SPR counter overflows");
  value=next;return true;
}
bool component(const fixed_tree& whole,uint64_t root,uint64_t suppressed,uint64_t sibling,
    fixed_tree& out,meter& work) noexcept {
  out.nodes.clear();out.children.clear();out.members.clear();out.cut=0;
  if(root>=whole.nodes.size())return fail(work.err,errc::invalid_graph,root,"RS SPR component root is invalid");
  if(!out.nodes.push({root,none,none,0,0,false},work.err))return false;
  for(size_t id=0;id<out.nodes.size();++id){
    if(!work.take())return false;
    auto node=out.nodes[id];const auto original=node.source;
    if(original>=whole.nodes.size())return fail(work.err,errc::invalid_graph,original,"RS SPR component form is invalid");
    const auto& input=whole.nodes[size_t(original)];node.logical_leaf=input.logical_leaf;
    node.children_begin=out.children.size();
    for(uint64_t c=0;c<input.child_count;++c){
      if(!work.take())return false;
      auto child=whole.children[size_t(input.children_begin+c)];
      if(child==suppressed)child=sibling;
      if(child>=whole.nodes.size())return fail(work.err,errc::invalid_graph,child,"RS SPR component child is invalid");
      const auto local=out.nodes.size();
      if(!out.nodes.push({child,id,none,0,0,false},work.err)||!out.children.push(local,work.err))return false;
    }
    node.child_count=out.children.size()-node.children_begin;
    // Queue IDs are whole-tree locals until each queued node is processed.
    node.source=input.source;out.nodes[id]=node;
  }
  return work.take(0);
}
bool response(const message& part,unsigned state,uint64_t& value,error& err) noexcept {
  if(!part.states||part.states>15||part.minimum==none)
    return fail(err,errc::invalid_graph,0,"RS SPR attached response is invalid");
  return rs_context_detail::sum_cost(part.minimum,uint64_t(!(part.states&(1u<<state))),value,err);
}
bool attach(const cost_row& row,message& out,error& err) noexcept {
  auto best=row.cost[0];
  for(unsigned state=1;state<4;++state)if(row.cost[state]<best)best=row.cost[state];
  if(best==none)return fail(err,errc::invalid_graph,0,"RS SPR component has no feasible state");
  uint8_t states{};
  for(unsigned state=0;state<4;++state)if(row.cost[state]==best)states|=uint8_t(1u<<state);
  out={best,states};return true;
}
bool incoming_tile(const fixed_tree& tree,const rs_tree& classes,uint64_t first,uint64_t count,uint64_t width,
    const buffer<message>& inside,buffer<message>& incoming,meter& work,uint64_t& cells) noexcept {
  for(size_t id=0;id<tree.nodes.size();++id){
    const auto& node=tree.nodes[id];
    for(uint64_t col=0;col<count;++col){
      if(!work.take()||!add_count(cells,1,work.err))return false;
      if(!id){
        const auto* cls=classes.class_info(first+col);
        if(!cls||cls->reference>3)return fail(work.err,errc::invalid_graph,first+col,"RS SPR reference class is invalid");
        incoming[size_t(col)]={0,uint8_t(1u<<cls->reference)};continue;
      }
      if(node.parent>=id)return fail(work.err,errc::invalid_graph,id,"RS SPR incoming parent order is invalid");
      const auto& parent=tree.nodes[size_t(node.parent)];
      if(parent.child_count!=2)return fail(work.err,errc::invalid_graph,id,"RS SPR residual is not binary");
      const auto left=tree.children[size_t(parent.children_begin)],right=tree.children[size_t(parent.children_begin+1)];
      const auto sibling=left==id?right:left;
      if((left!=id&&right!=id)||sibling>=tree.nodes.size())return fail(work.err,errc::invalid_graph,id,"RS SPR incoming sibling is invalid");
      cost_row row{};
      for(unsigned state=0;state<4;++state){
        if(!work.take())return false;
        uint64_t a{},b{};
        if(!response(incoming[size_t(node.parent*width+col)],state,a,work.err)||
           !response(inside[size_t(sibling*width+col)],state,b,work.err)||
           !rs_context_detail::sum_cost(a,b,row.cost[state],work.err))return false;
      }
      if(!attach(row,incoming[size_t(id*width+col)],work.err))return false;
    }
  }
  return work.take(0);
}
} // namespace

namespace rs_spr_detail {
// Keep the existing App sampling stream without bringing graph/sampling-plan
// machinery into this separately compiled proposal kernel.
static uint64_t mix(uint64_t value) noexcept {
  value=(value^(value>>30))*uint64_t{0xbf58476d1ce4e5b9ULL};
  value=(value^(value>>27))*uint64_t{0x94d049bb133111ebULL};
  return value^(value>>31);
}
bool draw_ordinal(uint64_t& state,uint64_t bound,uint64_t& ordinal,uint64_t& draws,uint64_t& final_state,
    meter& work) noexcept {
  if(!bound)return fail(work.err,errc::invalid_graph,0,"RS locus proposal has no sampled pair domain");
  if(bound==1){ordinal=0;return true;}
  const auto threshold=(uint64_t{0}-bound)%bound;
  for(;;){
    if(!work.take())return false;
    if(draws==none)return fail(work.err,errc::overflow,0,"RS locus RNG draw count overflows");
    state+=uint64_t{0x9e3779b97f4a7c15ULL};
    ++draws;final_state=state;
    const auto value=mix(state);
    if(value>=threshold){ordinal=value%bound;return true;}
  }
}

bool prepare_residual(const fixed_tree& whole,uint64_t cut,fixed_tree& residual,uint64_t& bridge,meter& work) noexcept {
  if(!work.take())return false;
  if(!cut||cut>=whole.nodes.size())return fail(work.err,errc::invalid_graph,cut,"RS SPR residual cut is invalid");
  const auto parent=whole.nodes[size_t(cut)].parent;
  if(parent>=whole.nodes.size())return fail(work.err,errc::invalid_graph,cut,"RS SPR residual parent is invalid");
  const auto& p=whole.nodes[size_t(parent)];
  if(p.child_count!=2)return fail(work.err,errc::invalid_graph,parent,"RS SPR residual parent is not binary");
  const auto a=whole.children[size_t(p.children_begin)],b=whole.children[size_t(p.children_begin+1)];
  const auto sibling=a==cut?b:a;
  if((a!=cut&&b!=cut)||sibling>=whole.nodes.size())return fail(work.err,errc::invalid_graph,cut,"RS SPR residual sibling is invalid");
  bridge=whole.nodes[size_t(sibling)].source;
  return component(whole,parent?0:sibling,parent,sibling,residual,work);
}

bool snapshot(const fixed_tree& whole,uint64_t source_cut,uint64_t target,
    rs_materialize_detail::tree& out,memory_budget& memory,meter& work) noexcept {
  buffer<uint64_t> queue{memory,true};
  return snapshot(whole,source_cut,target,out,queue,work);
}
bool snapshot(const fixed_tree& whole,uint64_t source_cut,uint64_t target,
    rs_materialize_detail::tree& out,buffer<uint64_t>& queue,meter& work) noexcept {
  out.nodes.clear();out.children.clear();queue.clear();
  uint64_t cut=none,parent=none,sibling=none,target_local=none;
  if(source_cut!=none){
    for(size_t id=0;id<whole.nodes.size();++id){
      if(!work.take())return false;
      if(whole.nodes[id].source==source_cut)cut=id;
      if(whole.nodes[id].source==target)target_local=id;
    }
    if(!cut||cut==none||target_local==none)return fail(work.err,errc::invalid_graph,source_cut,"RS SPR selected move is invalid");
    parent=whole.nodes[size_t(cut)].parent;const auto& p=whole.nodes[size_t(parent)];
    const auto a=whole.children[size_t(p.children_begin)],b=whole.children[size_t(p.children_begin+1)];sibling=a==cut?b:a;
  }
  const auto root=parent==0?sibling:uint64_t{0};
  // Queue MAX is a fresh graft, not UA. It replaces exactly one residual
  // incoming edge, including the virtual UA stem when target is the root.
  if(!queue.push(source_cut!=none&&root==target_local?none:root,work.err))return false;
  for(size_t id=0;id<queue.size();++id){
    if(!work.take())return false;
    const auto input=queue[id];rs_materialize_detail::node node{};node.children_begin=out.children.size();
    if(input==none){
      if(!queue.push(target_local,work.err)||!out.children.push(queue.size()-1,work.err)||
         !queue.push(cut,work.err)||!out.children.push(queue.size()-1,work.err))return false;
      node.child_count=2;
    }else{
      const auto& original=whole.nodes[size_t(input)];node.logical_leaf=original.logical_leaf;
      for(uint64_t c=0;c<original.child_count;++c){
        if(!work.take())return false;
        auto child=whole.children[size_t(original.children_begin+c)];
        if(child==parent)child=sibling;
        if(source_cut!=none&&child==target_local)child=none;
        if(!queue.push(child,work.err)||!out.children.push(queue.size()-1,work.err))return false;
      }
      node.child_count=original.child_count;
    }
    if(!out.nodes.push(node,work.err))return false;
    if(queue.size()>whole.nodes.size())return fail(work.err,errc::invalid_graph,source_cut,"RS SPR selected topology exceeds carrier");
  }
  if(out.nodes.size()!=whole.nodes.size())return fail(work.err,errc::invalid_graph,source_cut,"RS SPR selected topology changed node count");
  return work.take(0);
}

bool prepare_cut(const fixed_tree& whole,uint64_t cut,cut_tree& out,meter& work) noexcept {
  if(!work.take())return false;
  if(!cut||cut>=whole.nodes.size())return fail(work.err,errc::invalid_graph,cut,"RS SPR cut must be a proper nonroot subtree");
  const auto parent=whole.nodes[size_t(cut)].parent;
  if(parent>=whole.nodes.size())return fail(work.err,errc::invalid_graph,cut,"RS SPR cut parent is invalid");
  const auto& p=whole.nodes[size_t(parent)];
  if(p.child_count!=2)return fail(work.err,errc::unsupported,parent,"RS SPR requires binary free forms");
  const auto a=whole.children[size_t(p.children_begin)],b=whole.children[size_t(p.children_begin+1)];
  const auto sibling=a==cut?b:a;
  if((a!=cut&&b!=cut)||sibling>=whole.nodes.size())return fail(work.err,errc::invalid_graph,cut,"RS SPR cut sibling is invalid");
  if(!component(whole,cut,none,none,out.pruned,work)||
     !component(whole,parent?0:sibling,parent,sibling,out.residual,work))return false;
  out.bridge=whole.nodes[size_t(sibling)].source;
  if(!out.residual_index.resize(whole.nodes.size(),work.err))return false;
  for(auto& id:out.residual_index){if(!work.take())return false;id=none;}
  for(size_t i=0;i<out.residual.nodes.size();++i){
    if(!work.take())return false;
    const auto source=out.residual.nodes[i].source;
    if(source>=out.residual_index.size()||out.residual_index[size_t(source)]!=none)
      return fail(work.err,errc::invalid_graph,source,"RS SPR residual source index is invalid");
    out.residual_index[size_t(source)]=i;
  }
  if(out.pruned.nodes.size()+out.residual.nodes.size()+1!=whole.nodes.size())
    return fail(work.err,errc::invalid_graph,cut,"RS SPR components do not partition the carrier");
  return work.take(0);
}
} // namespace rs_spr_detail

bool rs_fold::spr_sweep_from(const rs_fold& source,const load_options& output,memory_budget& query,
    rs_spr_limits limits,rs_spr_metrics& report,error& err) noexcept {
  report={};
  if(attempted_){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS SPR output initialized twice");}
  attempted_=true;
  if(!source.usable()||source.metrics().root_union){report.status=rs_status::unsupported;
    return fail(err,errc::unsupported,0,"RS SPR needs one ready fixed binary carrier");}
  if(!output.memory||output.memory==&query||output.memory==source.storage_->memory_||&query==source.storage_->memory_||
     output.memory==source.storage_->observation_owner_->memory_||&query==source.storage_->observation_owner_->memory_){
    report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS SPR needs private output and query budgets");}
  report.nodes=source.node_count();report.classes=source.observations().class_count();
  report.reuse_enabled=limits.reuse_inside;
  report.sites=source.observations().site_count();report.logical_leaves=source.observations().leaf_count();
  rs_context_limits local_limits{.work=limits.work,.max_classes=limits.max_classes,.tile_classes=limits.tile_classes,.cancellation=limits.cancellation};
  meter work{local_limits,report.work,report.cancelled,err};
  rs_envelope_limits emit_limits{.work=limits.work,.max_classes=limits.max_classes,.tile_classes=limits.tile_classes,.cancellation=limits.cancellation,.retain_rows=false};
  rs_envelope_detail::meter emit_work{emit_limits,report.work,report.cancelled,err};
  uint64_t best{},saved_ua{},selected_cut=none,selected_target=none;
  const bool complete=[&]() noexcept {
    if(!work.take())return false;
    if(!limits.tile_classes)return fail(err,errc::invalid_graph,0,"RS SPR tile width must be positive");
    if(limits.reuse_inside&&(!limits.cut_batch||limits.cut_batch>64))
      return fail(err,errc::invalid_graph,limits.cut_batch,"RS SPR reuse cut batch must be 1..64");
    if(report.classes>limits.max_classes)return fail(err,errc::resource_limit,report.classes,"RS SPR class limit reached");
    if(output.root_boundary.storage||output.root_boundary.genome.id||output.root_boundary.genome.count)
      return fail(err,errc::unsupported,0,"RS SPR keeps the original fixed-reference UA");
    const bool searched=[&]() noexcept {
      fixed_tree whole{query};buffer<uint64_t> index{query,true},subtree{query,true};
      const auto prepare_begin=report.work;
      const bool prepared=[&]() noexcept {
        if(!rs_context_detail::prepare_tree(source,source.root(),source.root(),whole,work))return false;
        if(whole.nodes.size()!=report.nodes)return fail(err,errc::invalid_graph,0,"RS SPR fixed carrier contains unreachable forms");
        if(!index.resize(size_t(report.nodes),err)||!subtree.resize(whole.nodes.size(),err))return false;
        for(auto& id:index){if(!work.take())return false;id=none;}
        for(size_t id=whole.nodes.size();id-- >0;){
          if(!work.take())return false;
          const auto& n=whole.nodes[id];
          if(n.source>=index.size()||index[size_t(n.source)]!=none)return fail(err,errc::invalid_graph,n.source,"RS SPR fixed source index is invalid");
          index[size_t(n.source)]=id;
          if(n.logical_leaf==none&&n.child_count!=2)return fail(err,errc::unsupported,n.source,"RS SPR requires every free inner form to be binary");
          uint64_t count=1;
          for(uint64_t c=0;c<n.child_count;++c){
            if(!work.take())return false;
            if(!checked_add(count,subtree[size_t(whole.children[size_t(n.children_begin+c)])],count))
              return fail(err,errc::overflow,n.source,"RS SPR subtree size overflows");
          }
          subtree[id]=count;
          if(id&&(!add_count(report.cuts,1,err)||!add_count(report.moves,report.nodes-count-2,err)))return false;
        }
        if(report.cuts>limits.max_cuts||report.moves>limits.max_moves)
          return fail(err,errc::resource_limit,report.moves,"RS SPR complete neighborhood admission limit reached");
        return work.take(0);
      }();
      report.prepare_work=report.work-prepare_begin;
      if(!prepared)return false;
      report.prepared=true;
      const auto seed_begin=report.work;rs_score_metrics seed{};
      const bool seeded=source.score({limits.work.max_work-report.work},seed,err,&query);
      report.work+=seed.work;report.seed_work=report.work-seed_begin;
      if(!seeded||!work.take(0))return false;
      best=seed.score;saved_ua=seed.ua_score;report.seed_score=best;report.seed_ua_score=saved_ua;report.seed_verified=true;
      const auto search_begin=report.work;
      const bool swept=[&]() noexcept {
        const auto width=report.classes<limits.tile_classes?report.classes:limits.tile_classes;
        report.max_tile_classes=width;
        if(limits.reuse_inside){
          rs_spr_detail::sweep_rank rank{best,selected_cut,selected_target};
          const bool scored=rs_spr_detail::reuse_search(source,whole,index,subtree,limits,query,work,report,rank);
          if(scored){best=rank.score;selected_cut=rank.cut;selected_target=rank.target;}
          return scored;
        }
        rs_spr_detail::cut_tree cut{query};buffer<message> pruned{query,true},residual{query,true},incoming{query,true};
        buffer<cost_row> raw{query,true};buffer<uint64_t> totals{query,true};
        for(uint64_t source_id=0;source_id<report.nodes;++source_id){
          if(!work.take())return false;
          const auto local=index[size_t(source_id)];if(!local||local==none)continue;
          ++report.cuts_started;
          if(!rs_spr_detail::prepare_cut(whole,local,cut,work))return false;
          const auto targets=cut.residual.nodes.size()-1;
          if(targets){
            uint64_t source_cells{},residual_cells{};
            if(!checked_mul(cut.pruned.nodes.size(),width,source_cells)||!checked_mul(cut.residual.nodes.size(),width,residual_cells)||
               source_cells>__SIZE_MAX__||residual_cells>__SIZE_MAX__||width>__SIZE_MAX__)
              return fail(err,errc::overflow,source_id,"RS SPR tile plane span overflows");
            if(!pruned.resize(size_t(source_cells),err)||!residual.resize(size_t(residual_cells),err)||
               !incoming.resize(size_t(residual_cells),err)||!raw.resize(size_t(width),err)||!totals.resize(cut.residual.nodes.size(),err))return false;
            for(auto& value:totals){if(!work.take())return false;value=0;}
            for(uint64_t first=0;first<report.classes;){
              if(!work.take())return false;
              const auto remaining=report.classes-first,count=remaining<width?remaining:width;++report.tiles;
              if(!rs_context_detail::inside_tile(source,source.observations(),cut.pruned,first,count,width,pruned,raw,work,report.inside_node_class_cells)||
                 !rs_context_detail::inside_tile(source,source.observations(),cut.residual,first,count,width,residual,raw,work,report.inside_node_class_cells)||
                 !incoming_tile(cut.residual,source.observations(),first,count,width,residual,incoming,work,report.outside_node_class_cells))return false;
              for(size_t target=0;target<cut.residual.nodes.size();++target){
                if(cut.residual.nodes[target].source==cut.bridge)continue;
                for(uint64_t col=0;col<count;++col){
                  if(!work.take()||!add_count(report.target_class_cells,1,err))return false;
                  const auto joined=rs_joint_detail::minimum_three_attached(pruned[size_t(col)],
                    residual[size_t(target*width+col)],incoming[size_t(target*width+col)]);
                  for(unsigned state=0;state<4;++state){
                    if(!work.take())return false;
                    if(joined.status!=rs_joint_detail::attached_triple_status::matched&&joined.failure_state==state){
                      if(joined.status==rs_joint_detail::attached_triple_status::invalid_response)
                        return fail(err,errc::invalid_graph,0,"RS SPR attached response is invalid");
                      return fail(err,errc::overflow,0,"RS context finite cost overflows");
                    }
                  }
                  const auto minimum=joined.minimum;
                  const auto* cls=source.observations().class_info(first+col);uint64_t weighted{};
                  if(!cls||!checked_mul(minimum,cls->weight,weighted)||!checked_add(totals[target],weighted,totals[target]))
                    return fail(err,errc::overflow,first+col,"RS SPR weighted target total overflows");
                }
              }
              first+=count;if(first>report.classes_completed)report.classes_completed=first;
            }
            if(!work.take(0))return false;
            // Provisional exhaustive ranks are never incumbents or bounds.
            // Original source/target IDs decide equal TOTALs, identity first.
            for(uint64_t target=0;target<report.nodes;++target){
              if(!work.take())return false;
              const auto at=cut.residual_index[size_t(target)];
              if(at==none||target==cut.bridge)continue;
              if(totals[size_t(at)]<best){best=totals[size_t(at)];selected_cut=source_id;selected_target=target;}
            }
          }
          if(!work.take(0)||!add_count(report.moves_scored,targets,err))return false;
          ++report.cuts_completed;
        }
        if(report.moves_scored!=report.moves||report.cuts_completed!=report.cuts)
          return fail(err,errc::invalid_graph,0,"RS SPR complete sweep coverage disagrees");
        return work.take(0);
      }();
      report.search_work=report.work-search_begin;
      if(!swept)return false;
      if(selected_cut!=none){
        const auto begin=report.work,baseline=output.memory->current();rs_joint_metrics staged{};uint64_t ua{};
        const bool verified=[&]() noexcept {
          ++report.winner_attempts;rs_materialize_detail::tree selected{query};
          if(!rs_spr_detail::snapshot(whole,selected_cut,selected_target,selected,query,work))return false;
          rs_fold temporary{};
          if(!temporary.emit_fixed_tree(source,selected,output,query,emit_work,staged,rs_normalization::explicit_binary,err))return false;
          rs_score_metrics check{};const bool scored=temporary.score({limits.work.max_work-report.work},check,err,&query);
          report.work+=check.work;report.winner_score_work+=check.work;
          if(!scored||!work.take(0))return false;
          if(check.score!=best)return fail(err,errc::invalid_graph,0,"RS SPR terminal winner TOTAL verification disagrees");
          ua=check.ua_score;return true;
        }();
        report.winner_work=report.work-begin;report.winner_materialized_nodes=staged.materialized_nodes;
        report.winner_topology_copy_bytes=staged.topology_copy_bytes;
        if(output.memory->current()!=baseline)return fail(err,errc::invalid_graph,0,"RS SPR temporary winner did not retire owned storage");
        if(!verified||!work.take(0))return false;
        saved_ua=ua;++report.winner_verified;
      }
      return work.take(0);
    }();
    if(!searched||!work.take(0))return false;
    // ALL search/message/totals scratch is dead before final construction.
    fixed_tree whole{query};rs_materialize_detail::tree selected{query};rs_joint_metrics staged{};
    const bool emitted=rs_context_detail::prepare_tree(source,source.root(),source.root(),whole,work)&&
       rs_spr_detail::snapshot(whole,selected_cut,selected_target,selected,query,work)&&
       emit_fixed_tree(source,selected,output,query,emit_work,staged,rs_normalization::explicit_binary,err);
    report.materialized_nodes=staged.materialized_nodes;report.materialized_clade_members=staged.materialized_clade_members;
    report.topology_copy_bytes=staged.topology_copy_bytes;
    if(!emitted)return false;
    const bool scored=score({limits.work.max_work-report.work},report.verification,err,&query);
    report.work+=report.verification.work;
    if(!scored||!work.take(0))return false;
    if(report.verification.score!=best||report.verification.ua_score!=saved_ua)
      return fail(err,errc::invalid_graph,0,"RS SPR final TOTAL/UA verification disagrees");
    return true;
  }();
  if(!complete){
    if(err.code==errc::resource_limit)report.status=rs_status::incomplete;
    else if(err.code==errc::unsupported)report.status=rs_status::unsupported;
    else report.status=rs_status::invalid;
    release_backing(storage_);storage_=nullptr;
    report.verification.completed=false;report.verification.score=report.verification.ua_score=0;
    if(report.verification.prepared)report.verification.status=report.status;
    return false;
  }
  report.status=rs_status::complete;report.completed=report.verified=true;
  report.improved=selected_cut!=none;report.no_eligible=report.moves==0;
  report.plateau=!report.improved&&!report.no_eligible;
  report.selected_cut=selected_cut;report.selected_target=selected_target;report.score=best;report.ua_score=saved_ua;
  return true;
}
rs_spr_session::~rs_spr_session(){reset();}
void rs_spr_session::reset() noexcept {
  if(state_){state_->~state();memory_->deallocate(state_);state_=nullptr;}
  memory_=nullptr;
}
bool rs_spr_session::inspect(rs_spr_session_metrics& report,error& err) const noexcept {
  if(!state_)return fail(err,errc::invalid_graph,0,"RS SPR session is unavailable");
  report=state_->progress;return true;
}
bool rs_spr_session::begin(const rs_fold& source,memory_budget& query,rs_spr_limits limits,
    rs_spr_session_metrics& report,error& err) noexcept {
  report={};
  if(state_)return fail(err,errc::invalid_graph,0,"RS SPR session initialized twice");
  if(!source.usable()||source.metrics().root_union)
    return fail(err,errc::unsupported,0,"RS SPR session needs one ready fixed binary carrier");
  if(&query==source.storage_->memory_||&query==source.storage_->observation_owner_->memory_)
    return fail(err,errc::invalid_graph,0,"RS SPR session needs a private persistent query budget");
  if(!limits.reuse_inside||!limits.cut_batch||limits.cut_batch>64||!limits.tile_classes)
    return fail(err,errc::invalid_graph,0,"RS SPR session needs reuse, batch1..64 and a positive tile width");
  auto* allocation=query.allocate(sizeof(state),err);if(!allocation)return false;
  memory_=&query;state_=::new(allocation) state{query};auto& s=*state_;auto& sweep=s.progress.sweep;
  s.limits=limits;s.limits.cancellation={};
  sweep.nodes=source.node_count();sweep.classes=source.observations().class_count();
  sweep.sites=source.observations().site_count();sweep.logical_leaves=source.observations().leaf_count();sweep.reuse_enabled=true;
  rs_context_limits local{.work=limits.work,.max_classes=limits.max_classes,.tile_classes=limits.tile_classes,.cancellation=limits.cancellation};
  meter work{local,sweep.work,sweep.cancelled,err};
  const bool ready=[&]() noexcept {
    if(!s.source.share_from(source,err))return false;
    if(!work.take())return false;
    const auto prepare_begin=sweep.work;
    const bool prepared=[&]() noexcept {
      if(sweep.classes>limits.max_classes)return fail(err,errc::resource_limit,sweep.classes,"RS SPR session class limit reached");
      if(!rs_context_detail::prepare_tree(s.source,s.source.root(),s.source.root(),s.whole,work))return false;
      if(s.whole.nodes.size()!=sweep.nodes)return fail(err,errc::invalid_graph,0,"RS SPR session has unreachable forms");
      if(!s.index.resize(size_t(sweep.nodes),err)||!s.subtree.resize(s.whole.nodes.size(),err))return false;
      for(auto& value:s.index){if(!work.take())return false;value=none;}
      for(size_t id=s.whole.nodes.size();id-- >0;){
        if(!work.take())return false;
        const auto& node=s.whole.nodes[id];
        if(node.source>=s.index.size()||s.index[size_t(node.source)]!=none)
          return fail(err,errc::invalid_graph,node.source,"RS SPR session source index is invalid");
        s.index[size_t(node.source)]=id;
        if(node.logical_leaf==none&&node.child_count!=2)
          return fail(err,errc::unsupported,node.source,"RS SPR session requires binary free forms");
        uint64_t count=1;
        for(uint64_t c=0;c<node.child_count;++c){
          if(!work.take())return false;
          if(!checked_add(count,s.subtree[size_t(s.whole.children[size_t(node.children_begin+c)])],count))
            return fail(err,errc::overflow,node.source,"RS SPR session subtree size overflows");
        }
        s.subtree[id]=count;
        if(id&&(!add_count(sweep.cuts,1,err)||!add_count(sweep.moves,sweep.nodes-count-2,err)))return false;
      }
      if(sweep.cuts>limits.max_cuts||sweep.moves>limits.max_moves)
        return fail(err,errc::resource_limit,sweep.moves,"RS SPR session complete neighborhood limit reached");
      return work.take(0);
    }();
    sweep.prepare_work=sweep.work-prepare_begin;if(!prepared)return false;sweep.prepared=true;
    rs_score_metrics seed{};const auto seed_begin=sweep.work;
    const bool seeded=s.source.score({limits.work.max_work-sweep.work},seed,err,&query);
    if(!add_count(sweep.work,seed.work,err))return false;
    sweep.seed_work=sweep.work-seed_begin;
    if(!seeded||!work.take(0))return false;
    sweep.seed_verified=true;sweep.seed_score=seed.score;sweep.seed_ua_score=seed.ua_score;
    s.rank={seed.score,none,none};s.search_begin=sweep.work;
    sweep.max_tile_classes=sweep.classes<limits.tile_classes?sweep.classes:limits.tile_classes;
    auto* engine_allocation=query.allocate(sizeof(rs_spr_detail::reuse_state),err);if(!engine_allocation)return false;
    s.engine=::new(engine_allocation) rs_spr_detail::reuse_state{query};
    return rs_spr_detail::reuse_prepare(*s.engine,s.whole,s.index,s.subtree,s.limits,query,work,sweep);
  }();
  if(sweep.seed_verified)s.synchronize();
  if(!ready){
    sweep.status=err.code==errc::resource_limit?rs_status::incomplete:err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
    s.progress.stop_error=err;s.progress.stop=sweep.cancelled?rs_spr_session_stop::cancelled:
      err.code==errc::resource_limit?rs_spr_session_stop::resource_limit:rs_spr_session_stop::invalid;
    if(sweep.seed_verified&&err.code==errc::resource_limit){
      s.progress.phase=rs_spr_session_phase::stopped;s.retire_engine();s.retire_tree();report=s.progress;err={};return true;
    }
    report=s.progress;reset();return false;
  }
  sweep.status=rs_status::incomplete;
  s.progress.phase=s.progress.neighborhood_complete?rs_spr_session_phase::scanned:rs_spr_session_phase::paused;
  if(s.progress.neighborhood_complete)s.retire_engine();
  report=s.progress;return true;
}
bool rs_spr_session::advance(uint64_t max_batches,rs_spr_session_metrics& report,error& err,ogi::stop_token cancellation) noexcept {
  return advance_impl(max_batches,report,err,cancellation,nullptr);
}
bool rs_spr_session::advance_parallel(uint64_t max_batches,sampling_executor& executor,rs_spr_execution_limits limits,
    rs_spr_session_metrics& report,rs_spr_execution_metrics& runtime,error& err,ogi::stop_token cancellation) noexcept {
  runtime={};runtime.attempted=true;runtime.workers_requested=limits.max_lanes;
  const auto started=clock_ns();
  struct elapsed {uint64_t start;uint64_t& out;~elapsed(){out=clock_ns()-start;}} timer{started,runtime.total_ns};
  if(!limits.max_lanes||limits.max_lanes>64||!limits.max_scratch_bytes)
    return fail(err,errc::invalid_graph,0,"invalid RS SPR execution limits");
  if(!state_||!max_batches||state_->progress.phase!=rs_spr_session_phase::paused){
    runtime.completed=advance_impl(max_batches,report,err,cancellation,nullptr);return runtime.completed;
  }
  rs_spr_execution_detail::context call{executor,limits,runtime,state_->query};
  runtime.completed=advance_impl(max_batches,report,err,cancellation,&call);
  runtime.cancelled=runtime.cancelled||report.sweep.cancelled;return runtime.completed;
}
bool rs_spr_session::advance_impl(uint64_t max_batches,rs_spr_session_metrics& report,error& err,
    ogi::stop_token cancellation,rs_spr_execution_detail::context* execution) noexcept {
  if(!state_)return fail(err,errc::invalid_graph,0,"RS SPR session is unavailable");
  auto& s=*state_;if(!max_batches||s.progress.phase==rs_spr_session_phase::scanned)return inspect(report,err);
  if(s.progress.phase!=rs_spr_session_phase::paused)
    return fail(err,errc::invalid_graph,0,"RS SPR session is terminal, not resumable");
  auto& sweep=s.progress.sweep;
  rs_context_limits local{.work=s.limits.work,.max_classes=s.limits.max_classes,.tile_classes=s.limits.tile_classes,.cancellation=cancellation};
  meter work{local,sweep.work,sweep.cancelled,err};
  if(!add_count(s.progress.advances,1,err)){
    s.progress.phase=rs_spr_session_phase::stopped;s.progress.stop=rs_spr_session_stop::invalid;
    s.progress.stop_error=err;sweep.status=rs_status::invalid;s.retire_engine();s.retire_tree();report=s.progress;return false;
  }
  const bool advanced=rs_spr_detail::reuse_advance(*s.engine,s.source,s.whole,s.index,s.subtree,s.limits,
    s.query,work,sweep,s.rank,max_batches,execution);
  s.synchronize();
  if(!advanced){
    s.progress.phase=rs_spr_session_phase::stopped;s.progress.stop_error=err;
    s.progress.stop=sweep.cancelled?rs_spr_session_stop::cancelled:
      err.code==errc::resource_limit?rs_spr_session_stop::resource_limit:rs_spr_session_stop::invalid;
    sweep.status=err.code==errc::resource_limit?rs_status::incomplete:rs_status::invalid;
    s.retire_engine();s.retire_tree();report=s.progress;
    if(err.code==errc::resource_limit){err={};return true;}return false;
  }
  if(s.progress.neighborhood_complete){s.progress.phase=rs_spr_session_phase::scanned;s.retire_engine();}
  report=s.progress;return true;
}
bool rs_spr_session::finish(rs_fold& destination,const load_options& output,rs_spr_session_metrics& report,
    error& err,ogi::stop_token cancellation) noexcept {
  if(!state_)return fail(err,errc::invalid_graph,0,"RS SPR session is unavailable");
  auto& s=*state_;auto& sweep=s.progress.sweep;
  if(s.progress.phase==rs_spr_session_phase::finished||s.progress.stop==rs_spr_session_stop::invalid||destination.attempted_)
    return fail(err,errc::invalid_graph,0,"RS SPR session or output cannot be finished");
  if(!output.memory||output.memory==memory_||output.memory==s.source.storage_->memory_||
     output.memory==s.source.storage_->observation_owner_->memory_||output.root_boundary.storage||
     output.root_boundary.genome.id||output.root_boundary.genome.count)
    return fail(err,errc::invalid_graph,0,"RS SPR session finish needs a private ordinary-UA output");
  if(s.progress.phase==rs_spr_session_phase::paused){
    s.progress.phase=rs_spr_session_phase::stopped;s.progress.stop=rs_spr_session_stop::early_finish;
  }
  s.retire_engine();
  if(s.progress.phase==rs_spr_session_phase::scanned){
    rs_context_limits local{.work=s.limits.work,.max_classes=s.limits.max_classes,.tile_classes=s.limits.tile_classes,.cancellation=cancellation};
    meter work{local,sweep.work,sweep.cancelled,err};
    rs_envelope_limits emit_limits{.work=s.limits.work,.max_classes=s.limits.max_classes,.tile_classes=s.limits.tile_classes,.cancellation=cancellation,.retain_rows=false};
    rs_envelope_detail::meter emit_work{emit_limits,sweep.work,sweep.cancelled,err};
    rs_fold candidate{};rs_joint_metrics materialization{};const auto begin=sweep.work;
    const bool verified=[&]() noexcept {
      if(!work.take(0))return false;
      rs_materialize_detail::tree selected{s.query};
      if(!rs_spr_detail::snapshot(s.whole,s.rank.cut,s.rank.target,selected,s.query,work))return false;
      s.retire_tree();
      if(!candidate.emit_fixed_tree(s.source,selected,output,s.query,emit_work,materialization,rs_normalization::explicit_binary,err))return false;
      const bool scored=candidate.score({s.limits.work.max_work-sweep.work},sweep.verification,err,&s.query);
      if(!add_count(sweep.work,sweep.verification.work,err))return false;
      if(!scored||!work.take(0))return false;
      if(sweep.verification.score!=s.rank.score||(s.rank.cut==none&&sweep.verification.ua_score!=sweep.seed_ua_score))
        return fail(err,errc::invalid_graph,0,"RS SPR session final whole verification disagrees");
      return true;
    }();
    sweep.winner_work=sweep.work-begin;sweep.winner_score_work=sweep.verification.work;
    sweep.materialized_nodes=materialization.materialized_nodes;sweep.materialized_clade_members=materialization.materialized_clade_members;
    sweep.topology_copy_bytes=materialization.topology_copy_bytes;
    if(verified){
      destination.attempted_=true;destination.storage_=candidate.storage_;candidate.storage_=nullptr;
      sweep.status=rs_status::complete;sweep.completed=sweep.verified=true;
      sweep.improved=s.rank.cut!=none;sweep.no_eligible=sweep.moves==0;sweep.plateau=!sweep.improved&&!sweep.no_eligible;
      sweep.selected_cut=s.rank.cut;sweep.selected_target=s.rank.target;sweep.score=sweep.verification.score;sweep.ua_score=sweep.verification.ua_score;
      s.progress.retained=true;s.progress.retained_is_seed=!sweep.improved;
      s.progress.retained_score=sweep.score;s.progress.retained_ua_score=sweep.ua_score;
      s.progress.phase=rs_spr_session_phase::finished;
    }else{
      s.progress.phase=rs_spr_session_phase::stopped;s.progress.stop_error=err;
      s.progress.stop=sweep.cancelled?rs_spr_session_stop::cancelled:
        err.code==errc::resource_limit?rs_spr_session_stop::resource_limit:rs_spr_session_stop::invalid;
      sweep.status=err.code==errc::resource_limit?rs_status::incomplete:rs_status::invalid;
      sweep.verification.completed=false;sweep.verification.score=sweep.verification.ua_score=0;
      if(err.code!=errc::resource_limit){s.retire_tree();report=s.progress;return false;}
    }
  }
  if(!s.progress.retained){
    s.retire_tree();
    if(cancellation.stop_requested()){
      sweep.cancelled=true;s.progress.stop=rs_spr_session_stop::cancelled;
      s.progress.stop_error={errc::resource_limit,sweep.work,"RS SPR session cancelled with a verified seed"};
    }else if(s.progress.stop==rs_spr_session_stop::none)s.progress.stop=rs_spr_session_stop::early_finish;
    if(!destination.share_from(s.source,err)){
      s.progress.phase=rs_spr_session_phase::stopped;s.progress.stop=rs_spr_session_stop::invalid;
      s.progress.stop_error=err;sweep.status=rs_status::invalid;report=s.progress;return false;
    }
    sweep.status=rs_status::incomplete;sweep.completed=sweep.verified=sweep.improved=sweep.plateau=sweep.no_eligible=false;
    s.progress.retained=true;s.progress.retained_is_seed=true;
    s.progress.retained_score=sweep.seed_score;s.progress.retained_ua_score=sweep.seed_ua_score;
    s.progress.phase=rs_spr_session_phase::finished;err={};
  }
  auto* source_storage=s.source.storage_;s.source.storage_=nullptr;rs_fold::release_backing(source_storage);
  report=s.progress;return true;
}
} // namespace ogi_phylo
