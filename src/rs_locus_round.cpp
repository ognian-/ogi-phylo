#include <ogi_phylo/rs_locus_round.hpp>
#include "rs_spr_internal.hpp"
#include "rs_fold_internal.hpp"
#include "rs_envelope_internal.hpp"

namespace ogi_phylo {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
using rs_context_detail::meter;
using rs_context_detail::fixed_tree;

// Keep the existing App sampling stream without bringing graph/sampling-plan
// machinery into this separately compiled proposal kernel.
uint64_t mix(uint64_t value) noexcept {
  value=(value^(value>>30))*uint64_t{0xbf58476d1ce4e5b9ULL};
  value=(value^(value>>27))*uint64_t{0x94d049bb133111ebULL};
  return value^(value>>31);
}
bool draw(uint64_t& state,uint64_t bound,uint64_t& ordinal,uint64_t& draws,uint64_t& final_state,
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
bool children(const rs_fold& source,uint64_t id,uint64_t (&out)[2],meter& work) noexcept {
  if(!work.take())return false;
  const auto* node=source.node(id);
  if(!node||node->logical_leaf!=none||node->partition_count!=1)
    return fail(work.err,errc::invalid_graph,id,"RS locus needs one fixed binary form");
  const auto* part=source.partition(node->partitions_begin);
  if(!part||part->slot_count!=2)
    return fail(work.err,errc::invalid_graph,id,"RS locus form is not binary");
  for(unsigned slot=0;slot<2;++slot){
    if(!work.take())return false;
    const auto* selected=source.slot(part->slots_begin+slot);
    if(!selected||selected->alternative_count!=1)
      return fail(work.err,errc::invalid_graph,id,"RS locus form has unresolved alternatives");
    out[slot]=source.alternative(selected->alternatives_begin);
    if(!source.node(out[slot]))return fail(work.err,errc::invalid_graph,id,"RS locus child is unavailable");
  }
  return true;
}
bool same_members(const rs_fold& a,uint64_t left,const rs_fold& b,uint64_t right,
    bool& equal,meter& work) noexcept {
  equal=false;
  if(!work.take())return false;
  const auto* x=a.node(left);const auto* y=b.node(right);
  if(!x||!y)return fail(work.err,errc::invalid_graph,0,"RS locus member view is unavailable");
  if(x->clade.count!=y->clade.count)return true;
  auto ac=a.begin_clade(left),bc=b.begin_clade(right);uint64_t count{};
  for(;;){
    if(!work.take())return false;
    uint64_t av{},bv{};const bool ar=a.next_clade(ac,av),br=b.next_clade(bc,bv);
    if(ar!=br)return true;
    if(!ar){
      if(count!=x->clade.count)return fail(work.err,errc::invalid_graph,left,"RS locus member count is invalid");
      equal=true;return true;
    }
    if(av!=bv)return true;
    ++count;
  }
}
bool check_outside(const rs_fold& source,uint64_t old_part,const rs_fold& proposal,uint64_t new_part,
    memory_budget& query,meter& work) noexcept {
  struct pair {uint64_t before{},after{};};buffer<pair> pending{query,true};
  if(!pending.push({source.root(),proposal.root()},work.err))return false;
  while(!pending.empty()){
    if(!work.take())return false;
    const auto current=pending[pending.size()-1];pending.pop();
    if(current.before==old_part){
      if(current.after!=new_part)return fail(work.err,errc::invalid_graph,new_part,"RS locus proposal moved its frozen attachment");
      continue;
    }
    if(current.after==new_part)return fail(work.err,errc::invalid_graph,new_part,"RS locus proposal changed its outside topology");
    const auto* a=source.node(current.before);const auto* b=proposal.node(current.after);
    if(!a||!b||a->logical_leaf!=b->logical_leaf)
      return fail(work.err,errc::invalid_graph,current.before,"RS locus proposal changed a frozen outside terminal");
    if(a->logical_leaf!=none)continue;
    uint64_t ac[2]{},bc[2]{};
    if(!children(source,current.before,ac,work)||!children(proposal,current.after,bc,work))return false;
    for(unsigned slot=0;slot<2;++slot)if(!pending.push({ac[slot],bc[slot]},work.err))return false;
  }
  return work.take(0);
}
bool check_domain(const rs_fold& source,uint64_t anchor,const uint64_t (&old_children)[2],
    const rs_fold& proposal,uint64_t slot,memory_budget& query,meter& work) noexcept {
  uint64_t current=none;
  for(uint64_t id=0;id<proposal.node_count();++id){
    if(!work.take())return false;
    const auto* node=proposal.node(id);
    if(!node||node->clade.count!=source.node(anchor)->clade.count)continue;
    bool equal{};if(!same_members(source,anchor,proposal,id,equal,work))return false;
    if(!equal)continue;
    if(current!=none)return fail(work.err,errc::invalid_graph,id,"RS locus proposal repeats its anchor clade");
    current=id;
  }
  if(current==none)return fail(work.err,errc::invalid_graph,anchor,"RS locus proposal lost its exact anchor members");
  uint64_t new_children[2]{};
  if(!children(proposal,current,new_children,work))return false;
  for(unsigned s=0;s<2;++s){
    bool equal{};if(!same_members(source,old_children[s],proposal,new_children[s],equal,work))return false;
    if(!equal)return fail(work.err,errc::invalid_graph,s,"RS locus proposal changed an ordered child member set");
  }
  return check_outside(source,old_children[slot],proposal,new_children[slot],query,work);
}
} // namespace

bool rs_fold::select_spr_locus(uint64_t min_leaves,uint64_t max_leaves,uint64_t& rng_state,
    rs_context_limits limits,rs_locus_selection_metrics& report,error& err) const noexcept {
  report={};report.min_leaves=min_leaves;report.max_leaves=max_leaves;
  report.initial_rng_state=report.final_rng_state=rng_state;
  if(!usable()){report.status=rs_status::invalid;
    return fail(err,errc::invalid_graph,0,"RS locus selection needs a ready carrier");}
  if(!fixed_storage()){report.status=rs_status::unsupported;
    return fail(err,errc::unsupported,0,"RS locus selection needs one fixed carrier");}
  report.classes=observations().class_count();report.sites=observations().site_count();
  report.logical_leaves=observations().leaf_count();
  meter work{limits,report.work,report.cancelled,err};
  // Fixed initialization emits only its root-reachable normalized forms;
  // emit_fixed_tree rebuilds a compact tree after SPR/materialization. Their
  // pinned observation/parent backings are separate from this node_count().
  // Root unions were rejected above, so these scans contain no historical ORs.
  const auto eligible=[&](uint64_t id,bool& accepted,uint64_t (&child_counts)[2]) noexcept {
    accepted=false;
    if(!work.take())return false;
    const auto* current=node(id);
    if(!current)return fail(err,errc::invalid_graph,id,"RS locus selection form is unavailable");
    if(id==root()||current->logical_leaf!=none||current->clade.count<min_leaves||current->clade.count>max_leaves)return true;
    uint64_t roots[2]{};
    if(!children(*this,id,roots,work))return false;
    for(unsigned slot=0;slot<2;++slot){
      if(!work.take())return false;
      child_counts[slot]=node(roots[slot])->clade.count;
    }
    accepted=child_counts[0]>=3&&child_counts[1]>=3;
    return true;
  };
  const bool completed=[&]() noexcept {
    if(!work.take())return false;
    if(!min_leaves||min_leaves>max_leaves)
      return fail(err,errc::invalid_graph,min_leaves,"RS locus selection needs a positive inclusive band");
    if(report.classes>limits.max_classes)
      return fail(err,errc::resource_limit,report.classes,"RS locus selection class limit reached");
    const auto scan_begin=report.work;
    const bool scanned=[&]() noexcept {
      for(uint64_t id=0;id<node_count();++id){
        bool accepted{};uint64_t child_counts[2]{};
        if(!eligible(id,accepted,child_counts))return false;
        if(accepted){
          if(!work.take())return false;
          if(report.eligible_loci==none)return fail(err,errc::overflow,id,"RS eligible locus count overflows");
          ++report.eligible_loci;
        }
      }
      return true;
    }();
    report.scan_work=report.work-scan_begin;
    if(!scanned)return false;
    report.prepared=true;
    if(!work.take(0))return false;
    if(!report.eligible_loci){report.no_eligible=true;return true;}
    const auto draw_begin=report.work;
    const bool drawn=work.take()&&draw(rng_state,report.eligible_loci,report.selected_ordinal,
      report.rng_draws,report.final_rng_state,work);
    report.draw_work=report.work-draw_begin;
    if(!drawn)return false;
    const auto select_begin=report.work;
    const bool selected=[&]() noexcept {
      uint64_t ordinal{};
      for(uint64_t id=0;id<node_count();++id){
        bool accepted{};uint64_t child_counts[2]{};
        if(!eligible(id,accepted,child_counts))return false;
        if(!accepted)continue;
        if(!work.take())return false;
        if(ordinal==report.selected_ordinal){
          if(!work.take(0))return false;
          report.selected_cut=id;report.part_leaves=node(id)->clade.count;
          report.child_leaves[0]=child_counts[0];report.child_leaves[1]=child_counts[1];
          return true;
        }
        ++ordinal;
      }
      return fail(err,errc::invalid_graph,report.selected_ordinal,"RS selected locus ordinal is unavailable");
    }();
    report.select_work=report.work-select_begin;
    if(!selected)return false;
    return work.take(0);
  }();
  report.final_rng_state=rng_state;
  if(!completed){
    report.status=err.code==errc::resource_limit?rs_status::incomplete:
      err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
    report.selected_ordinal=report.selected_cut=none;report.part_leaves=0;
    report.child_leaves[0]=report.child_leaves[1]=0;
    report.completed=report.no_eligible=report.selected=false;
    return false;
  }
  report.status=rs_status::complete;report.completed=true;report.selected=!report.no_eligible;
  return true;
}

bool rs_fold::spr_locus_proposal_from(const rs_fold& source,uint64_t anchor,uint64_t preferred_slot,
    uint64_t& rng_state,const load_options& output,memory_budget& query,rs_context_limits limits,
    rs_locus_proposal_metrics& report,error& err) noexcept {
  return spr_locus_selected_from(source,anchor,preferred_slot,rng_state,output,query,limits,report,true,err);
}
bool rs_fold::spr_locus_materialize_from(const rs_fold& source,uint64_t anchor,uint64_t preferred_slot,
    uint64_t& rng_state,const load_options& output,memory_budget& query,rs_context_limits limits,
    rs_locus_proposal_metrics& report,error& err) noexcept {
  return spr_locus_selected_from(source,anchor,preferred_slot,rng_state,output,query,limits,report,false,err);
}
bool rs_fold::spr_locus_selected_from(const rs_fold& source,uint64_t anchor,uint64_t preferred_slot,
    uint64_t& rng_state,const load_options& output,memory_budget& query,rs_context_limits limits,
    rs_locus_proposal_metrics& report,bool verify_whole,error& err) noexcept {
  report={};report.anchor_cut=anchor;report.initial_rng_state=report.final_rng_state=rng_state;
  if(attempted_){report.status=rs_status::invalid;
    return fail(err,errc::invalid_graph,0,"RS locus proposal output initialized twice");}
  attempted_=true;
  if(!source.fixed_storage()){report.status=rs_status::unsupported;
    return fail(err,errc::unsupported,0,"RS locus proposal needs one ready fixed carrier");}
  if(!output.memory||output.memory==&query||output.memory==source.storage_->memory_||
     output.memory==source.storage_->observation_owner_->memory_||&query==source.storage_->memory_||
     &query==source.storage_->observation_owner_->memory_){report.status=rs_status::invalid;
    return fail(err,errc::invalid_graph,0,"RS locus proposal needs private output and query budgets");}
  report.classes=source.observations().class_count();report.sites=source.observations().site_count();
  report.logical_leaves=source.observations().leaf_count();
  meter work{limits,report.work,report.cancelled,err};
  rs_envelope_limits emit_limits{.work=limits.work,.max_classes=limits.max_classes,.tile_classes=limits.tile_classes,
    .cancellation=limits.cancellation,.retain_rows=false};
  rs_envelope_detail::meter emit_work{emit_limits,report.work,report.cancelled,err};
  const bool completed=[&]() noexcept {
    if(!work.take())return false;
    if(preferred_slot>1||!limits.tile_classes)
      return fail(err,errc::invalid_graph,preferred_slot,"RS locus proposal slot or tile width is invalid");
    if(report.classes>limits.max_classes)return fail(err,errc::resource_limit,report.classes,"RS locus proposal class limit reached");
    if(output.root_boundary.storage||output.root_boundary.genome.id||output.root_boundary.genome.count)
      return fail(err,errc::unsupported,0,"RS locus proposal retains the original fixed-reference UA");
    if(anchor==source.root()||anchor>=source.node_count())
      return fail(err,errc::unsupported,anchor,"RS locus proposal anchor must be a proper internal clade");
    uint64_t anchor_children[2]{};
    if(!children(source,anchor,anchor_children,work))return false;
    report.slot_roots[0]=anchor_children[0];report.slot_roots[1]=anchor_children[1];
    fixed_tree whole{query};buffer<uint64_t> index{query,true},subtree{query,true};
    buffer<uint8_t> owner{query,true};uint64_t roots[2]{};
    const auto prepare_begin=report.work;
    const bool prepared=[&]() noexcept {
      if(!rs_context_detail::prepare_tree(source,source.root(),source.root(),whole,work))return false;
      if(whole.nodes.size()!=source.node_count())return fail(err,errc::invalid_graph,anchor,"RS locus fixed carrier has unreachable forms");
      if(!index.resize(whole.nodes.size(),err)||!subtree.resize(whole.nodes.size(),err)||!owner.resize(whole.nodes.size(),err))return false;
      for(auto& id:index){if(!work.take())return false;id=none;}
      for(auto& slot:owner){if(!work.take())return false;slot=2;}
      for(size_t id=whole.nodes.size();id-- >0;){
        if(!work.take())return false;
        const auto& node=whole.nodes[id];
        if(node.source>=index.size()||index[size_t(node.source)]!=none)
          return fail(err,errc::invalid_graph,node.source,"RS locus source identity is invalid");
        index[size_t(node.source)]=id;
        if(node.logical_leaf==none&&node.child_count!=2)
          return fail(err,errc::unsupported,node.source,"RS locus proposal requires binary free forms");
        uint64_t count=1;
        for(uint64_t c=0;c<node.child_count;++c){
          if(!work.take())return false;
          const auto child=whole.children[size_t(node.children_begin+c)];
          if(child<=id||child>=whole.nodes.size()||whole.nodes[size_t(child)].parent!=id||
             !checked_add(count,subtree[size_t(child)],count))
            return fail(err,errc::invalid_graph,node.source,"RS locus subtree accounting is invalid");
        }
        subtree[id]=count;
      }
      for(unsigned s=0;s<2;++s){
        roots[s]=index[size_t(anchor_children[s])];
        if(roots[s]==none)return fail(err,errc::invalid_graph,anchor_children[s],"RS locus child has no current source form");
        owner[size_t(roots[s])]=uint8_t(s);
      }
      for(size_t id=0;id<whole.nodes.size();++id){
        if(!work.take())return false;
        const auto slot=owner[id];if(slot>1)continue;
        const auto& node=whole.nodes[id];
        for(uint64_t c=0;c<node.child_count;++c){
          if(!work.take())return false;
          owner[size_t(whole.children[size_t(node.children_begin+c)])]=slot;
        }
        if(id==roots[slot])continue;
        const auto total=subtree[size_t(roots[slot])],pruned=subtree[id];
        if(pruned>total||total-pruned<2)
          return fail(err,errc::invalid_graph,node.source,"RS locus cut does not fit its child subtree");
        // A proper cut removes its subtree and one parent; the remaining
        // identity bridge is the sole excluded target in this child domain.
        if(!checked_add(report.eligible_moves[slot],total-pruned-2,report.eligible_moves[slot]))
          return fail(err,errc::overflow,node.source,"RS locus legal pair count overflows");
      }
      return work.take(0);
    }();
    report.prepare_work=report.work-prepare_begin;
    if(!prepared)return false;
    report.prepared=true;
    if(!report.eligible_moves[0]&&!report.eligible_moves[1]){report.no_eligible=true;return work.take(0);}
    const auto slot=report.eligible_moves[preferred_slot]?preferred_slot:1-preferred_slot;
    report.selected_slot=slot;
    const auto draw_begin=report.work;
    const bool selected=[&]() noexcept {
      if(!work.take()||!draw(rng_state,report.eligible_moves[slot],report.selected_ordinal,
          report.rng_draws,report.final_rng_state,work))return false;
      auto ordinal=report.selected_ordinal;uint64_t local_cut=none,targets{};
      for(uint64_t source_id=0;source_id<source.node_count();++source_id){
        if(!work.take())return false;
        const auto local=index[size_t(source_id)];
        if(local==none||owner[size_t(local)]!=slot||local==roots[slot])continue;
        const auto count=subtree[size_t(roots[slot])]-subtree[size_t(local)]-2;
        if(ordinal>=count){ordinal-=count;continue;}
        local_cut=local;targets=count;report.selected_cut=source_id;break;
      }
      if(local_cut==none)return fail(err,errc::invalid_graph,report.selected_ordinal,"RS locus sampled cut is unavailable");
      rs_spr_detail::cut_tree cut{query};
      if(!rs_spr_detail::prepare_cut(whole,local_cut,cut,work))return false;
      uint64_t admitted{};
      for(uint64_t source_id=0;source_id<source.node_count();++source_id){
        if(!work.take())return false;
        const auto local=index[size_t(source_id)];
        if(local==none||owner[size_t(local)]!=slot||source_id==cut.bridge||cut.residual_index[size_t(source_id)]==none)continue;
        if(admitted==ordinal)report.selected_target=source_id;
        ++admitted;
      }
      if(admitted!=targets||report.selected_target==none)
        return fail(err,errc::invalid_graph,report.selected_cut,"RS locus residual pair domain disagrees with admission");
      return work.take(0);
    }();
    report.draw_work=report.work-draw_begin;
    if(!selected)return false;
    rs_joint_metrics emitted{};
    const auto emit_begin=report.work;
    const bool materialized=[&]() noexcept {
      rs_materialize_detail::tree chosen{query};
      return rs_spr_detail::snapshot(whole,report.selected_cut,report.selected_target,chosen,query,work)&&
        emit_fixed_tree(source,chosen,output,query,emit_work,emitted,rs_normalization::explicit_binary,err)&&
        check_domain(source,anchor,anchor_children,*this,slot,query,work);
    }();
    report.emit_work=report.work-emit_begin;
    report.materialized_nodes=emitted.materialized_nodes;report.materialized_clade_members=emitted.materialized_clade_members;
    report.topology_copy_bytes=emitted.topology_copy_bytes;
    if(!materialized)return false;
    report.materialized=true;
    if(verify_whole){
      const bool scored=score({limits.work.max_work-report.work},report.verification,err,&query);
      report.score_work=report.verification.work;
      if(!checked_add(report.work,report.score_work,report.work))return fail(err,errc::overflow,0,"RS locus whole-score work overflows");
      if(!scored||!work.take(0))return false;
      report.score=report.verification.score;report.ua_score=report.verification.ua_score;
    }else if(!work.take(0))return false;
    return true;
  }();
  report.final_rng_state=rng_state;
  if(!completed){
    report.status=err.code==errc::resource_limit?rs_status::incomplete:
      err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
    release_backing(storage_);storage_=nullptr;report.score=report.ua_score=0;
    report.completed=report.no_eligible=report.verified=report.materialized=false;
    report.verification.completed=false;report.verification.score=report.verification.ua_score=0;
    if(report.verification.prepared)report.verification.status=report.status;
    return false;
  }
  report.status=rs_status::complete;report.completed=true;report.verified=verify_whole&&!report.no_eligible;
  return true;
}
} // namespace ogi_phylo
