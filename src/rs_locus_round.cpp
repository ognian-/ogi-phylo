#include <ogi_phylo/rs_locus_round.hpp>
#include "rs_spr_internal.hpp"
#include "rs_fold_internal.hpp"
#include "rs_envelope_internal.hpp"

namespace ogi_phylo {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
using rs_context_detail::meter;
using rs_context_detail::fixed_tree;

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
bool eligible_locus(const rs_fold& source,uint64_t id,uint64_t min_leaves,uint64_t max_leaves,
    bool& accepted,uint64_t (&child_counts)[2],meter& work,bool whole=false) noexcept {
  accepted=false;
  if(!work.take())return false;
  const auto* current=source.node(id);
  if(!current)return fail(work.err,errc::invalid_graph,id,"RS locus selection form is unavailable");
  if(id==source.root()||current->logical_leaf!=none||current->clade.count<min_leaves||current->clade.count>max_leaves)return true;
  uint64_t roots[2]{};
  if(!children(source,id,roots,work))return false;
  for(unsigned slot=0;slot<2;++slot){
    if(!work.take())return false;
    child_counts[slot]=source.node(roots[slot])->clade.count;
  }
  accepted=whole?current->clade.count>=3:child_counts[0]>=3&&child_counts[1]>=3;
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

struct rs_locus_selection_index::state {
  struct row {uint64_t cut{},part_leaves{},child_leaves[2]{};};
  rs_fold source;buffer<row> rows;
  uint64_t min_leaves{},max_leaves{},max_child_leaves{none},max_child_nodes{none};
  uint64_t max_whole_leaves{none},max_whole_nodes{none};
  uint64_t raw_eligible_loci{},metadata_excluded_loci{},admitted_slots{},metadata_excluded_slots{};
  bool ready{},canonical{},whole{};
  explicit state(memory_budget& owner) noexcept:rows{owner,true}{}
};

rs_locus_selection_index::~rs_locus_selection_index(){if(data_){data_->~state();memory_->deallocate(data_);}}

bool rs_locus_selection_index::initialize(const rs_fold& source,uint64_t min_leaves,uint64_t max_leaves,
    rs_context_limits limits,rs_locus_selection_index_metrics& report,error& err) noexcept {
  return initialize_selected(source,min_leaves,max_leaves,none,none,false,false,limits,report,err);
}
bool rs_locus_selection_index::initialize_canonical(const rs_fold& source,uint64_t min_leaves,uint64_t max_leaves,
    uint64_t max_child_leaves,uint64_t max_child_nodes,rs_context_limits limits,
    rs_locus_selection_index_metrics& report,error& err) noexcept {
  return initialize_selected(source,min_leaves,max_leaves,max_child_leaves,max_child_nodes,true,false,limits,report,err);
}
bool rs_locus_selection_index::initialize_whole(const rs_fold& source,uint64_t min_leaves,uint64_t max_leaves,
    uint64_t max_whole_leaves,uint64_t max_whole_nodes,rs_context_limits limits,
    rs_locus_selection_index_metrics& report,error& err) noexcept {
  return initialize_selected(source,min_leaves,max_leaves,max_whole_leaves,max_whole_nodes,true,true,limits,report,err);
}
bool rs_locus_selection_index::initialize_selected(const rs_fold& source,uint64_t min_leaves,uint64_t max_leaves,
    uint64_t max_child_leaves,uint64_t max_child_nodes,bool canonical,bool whole,
    rs_context_limits limits,rs_locus_selection_index_metrics& report,error& err) noexcept {
  report={};
  if(attempted_){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS locus index initialized twice");}
  attempted_=true;
  if(!source.usable()){report.status=rs_status::invalid;
    return fail(err,errc::invalid_graph,0,"RS locus index needs a ready carrier");}
  if(!source.fixed_storage()){report.status=rs_status::unsupported;
    return fail(err,errc::unsupported,0,"RS locus index needs one fixed carrier");}
  if(!memory_||memory_==source.storage_->memory_||memory_==source.storage_->observation_owner_->memory_){
    report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS locus index needs a private query budget");}
  meter work{limits,report.work,report.cancelled,err};
  const auto copied=[&](uint64_t bytes) noexcept {
    if(!checked_add(report.copy_bytes,bytes,report.copy_bytes))return fail(err,errc::overflow,0,"RS locus index copies overflow");
    memory_->note_copy(bytes);return true;
  };
  const bool completed=[&]() noexcept {
    // Admit state creation and eventual pin/owner retirement together.
    if(!work.take(2))return false;
    if(!min_leaves||min_leaves>max_leaves||(canonical&&(!max_child_leaves||!max_child_nodes)))
      return fail(err,errc::invalid_graph,min_leaves,"RS locus selection needs a positive inclusive band");
    if(source.observations().class_count()>limits.max_classes)
      return fail(err,errc::resource_limit,source.observations().class_count(),"RS locus selection class limit reached");
    auto* allocation=memory_->allocate(sizeof(state),err);if(!allocation)return false;
    data_=::new(allocation) state{*memory_};auto& data=*data_;
    if(!data.source.share_from(source,err))return false;
    report.pinned=true;if(!copied(sizeof(rs_fold*)))return false;
    data.min_leaves=min_leaves;data.max_leaves=max_leaves;data.canonical=canonical;data.whole=whole;
    if(whole){
      data.max_whole_leaves=max_child_leaves;data.max_whole_nodes=max_child_nodes;
      report.whole_locus=true;report.max_whole_leaves=max_child_leaves;report.max_whole_nodes=max_child_nodes;
    }else{data.max_child_leaves=max_child_leaves;data.max_child_nodes=max_child_nodes;}
    report.nodes=source.node_count();
    const auto append=[&](uint64_t id) noexcept {
      bool accepted{};uint64_t child_counts[2]{};
      if(!eligible_locus(data.source,id,min_leaves,max_leaves,accepted,child_counts,work,whole))return false;
      if(!accepted)return true;
      const auto child_fits=[&](uint64_t leaves) noexcept {
        return leaves<=max_child_leaves&&leaves<=max_child_nodes/2+max_child_nodes%2;
      };
      const uint64_t admitted=whole?uint64_t(child_fits(source.node(id)->clade.count)):
        canonical?uint64_t(child_fits(child_counts[0]))+uint64_t(child_fits(child_counts[1])):2;
      if(!checked_add(report.raw_eligible_loci,1,report.raw_eligible_loci)||
          (!whole&&(!checked_add(report.admitted_slots,admitted,report.admitted_slots)||
          !checked_add(report.metadata_excluded_slots,2-admitted,report.metadata_excluded_slots))))
        return fail(err,errc::overflow,id,"RS locus admission counts overflow");
      if(!admitted){
        if(!checked_add(report.metadata_excluded_loci,1,report.metadata_excluded_loci))
          return fail(err,errc::overflow,id,"RS excluded locus count overflows");
        return true;
      }
      if(!work.take())return false;
      if(report.eligible_loci==none)return fail(err,errc::overflow,id,"RS eligible locus count overflows");
      const state::row row{id,source.node(id)->clade.count,{child_counts[0],child_counts[1]}};
      const auto copies_before=memory_->tracked_copy_bytes();
      const bool pushed=data.rows.push(row,err);
      if(!checked_add(report.copy_bytes,memory_->tracked_copy_bytes()-copies_before,report.copy_bytes))
        return fail(err,errc::overflow,id,"RS locus index growth copies overflow");
      if(!pushed||!copied(sizeof(row)))return false;
      ++report.eligible_loci;return true;
    };
    if(!canonical){
      for(uint64_t id=0;id<report.nodes;++id)if(!append(id))return false;
    }else{
      struct frame {uint64_t id{};bool after{};};buffer<frame> pending{*memory_,true};
      const auto push=[&](frame next) noexcept {
        if(!work.take())return false;
        const auto before=memory_->tracked_copy_bytes();const bool pushed=pending.push(next,err);
        if(!checked_add(report.copy_bytes,memory_->tracked_copy_bytes()-before,report.copy_bytes))
          return fail(err,errc::overflow,0,"RS canonical locus copies overflow");
        return pushed&&copied(sizeof(frame));
      };
      if(!push({source.root(),false}))return false;
      uint64_t visited{};
      while(!pending.empty()){
        if(!work.take())return false;
        const auto current=pending[pending.size()-1];pending.pop();
        if(current.after){if(!append(current.id))return false;continue;}
        if(visited++>=report.nodes)return fail(err,errc::invalid_graph,current.id,"RS canonical locus topology repeats a node");
        const auto* node=source.node(current.id);
        if(!node)return fail(err,errc::invalid_graph,current.id,"RS canonical locus topology is unavailable");
        if(node->logical_leaf!=none)continue;
        uint64_t roots[2]{};if(!children(source,current.id,roots,work)||!push({current.id,true})||
            !push({roots[1],false})||!push({roots[0],false}))return false;
      }
    }
    if(!work.take(0))return false;
    data.raw_eligible_loci=report.raw_eligible_loci;data.metadata_excluded_loci=report.metadata_excluded_loci;
    data.admitted_slots=report.admitted_slots;data.metadata_excluded_slots=report.metadata_excluded_slots;
    if(whole)report.remaining_loci=report.eligible_loci;
    data.ready=true;return true;
  }();
  report.completed=completed;
  report.status=completed?rs_status::complete:err.code==errc::resource_limit?rs_status::incomplete:
    err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
  return completed;
}

bool rs_locus_selection_index::select(uint64_t& rng_state,rs_context_limits limits,
    rs_locus_selection_metrics& report,error& err) const noexcept {
  report={};report.initial_rng_state=report.final_rng_state=rng_state;
  if(!data_||!data_->ready){report.status=rs_status::invalid;
    return fail(err,errc::invalid_graph,0,"RS locus index is not complete");}
  const auto& data=*data_;
  report.min_leaves=data.min_leaves;report.max_leaves=data.max_leaves;
  report.classes=data.source.observations().class_count();report.sites=data.source.observations().site_count();
  report.logical_leaves=data.source.observations().leaf_count();report.eligible_loci=data.rows.size();report.prepared=true;
  report.raw_eligible_loci=data.raw_eligible_loci;report.metadata_excluded_loci=data.metadata_excluded_loci;
  report.admitted_slots=data.admitted_slots;report.metadata_excluded_slots=data.metadata_excluded_slots;
  report.max_child_leaves=data.max_child_leaves;report.max_child_nodes=data.max_child_nodes;
  if(data.whole){
    report.whole_locus=true;report.max_whole_leaves=data.max_whole_leaves;report.max_whole_nodes=data.max_whole_nodes;
    report.remaining_loci=report.eligible_loci;
  }
  meter work{limits,report.work,report.cancelled,err};
  const bool completed=[&]() noexcept {
    if(!work.take())return false;
    if(report.classes>limits.max_classes)
      return fail(err,errc::resource_limit,report.classes,"RS locus selection class limit reached");
    if(!work.take(0))return false;
    if(!report.eligible_loci){report.no_eligible=true;return true;}
    const auto draw_begin=report.work;
    const bool drawn=work.take()&&rs_spr_detail::draw_ordinal(rng_state,report.eligible_loci,report.selected_ordinal,
      report.rng_draws,report.final_rng_state,work);
    report.draw_work=report.work-draw_begin;
    if(!drawn)return false;
    const auto select_begin=report.work;
    const bool selected=[&]() noexcept {
      if(!work.take())return false;
      if(report.selected_ordinal>=data.rows.size())
        return fail(err,errc::invalid_graph,report.selected_ordinal,"RS selected locus ordinal is unavailable");
      const auto& row=data.rows[size_t(report.selected_ordinal)];
      if(!work.take(0))return false;
      report.selected_cut=row.cut;report.part_leaves=row.part_leaves;
      report.child_leaves[0]=row.child_leaves[0];report.child_leaves[1]=row.child_leaves[1];return true;
    }();
    report.select_work=report.work-select_begin;
    return selected&&work.take(0);
  }();
  report.final_rng_state=rng_state;
  if(!completed){
    report.status=err.code==errc::resource_limit?rs_status::incomplete:
      err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
    report.selected_ordinal=report.selected_cut=none;report.part_leaves=0;
    report.child_leaves[0]=report.child_leaves[1]=0;
    report.completed=report.no_eligible=report.selected=false;return false;
  }
  report.status=rs_status::complete;report.completed=true;report.selected=!report.no_eligible;return true;
}

bool rs_locus_selection_index::select_unseen(uint64_t& rng_state,const rs_locus_member_view* used,size_t used_count,
    rs_context_limits limits,rs_locus_selection_metrics& report,error& err) const noexcept {
  report={};err={};report.initial_rng_state=report.final_rng_state=rng_state;
  if(!data_||!data_->ready||!data_->whole){report.status=rs_status::invalid;
    return fail(err,errc::invalid_graph,0,"RS unseen selection needs a complete whole-locus index");}
  const auto& data=*data_;
  report.min_leaves=data.min_leaves;report.max_leaves=data.max_leaves;
  report.classes=data.source.observations().class_count();report.sites=data.source.observations().site_count();
  report.logical_leaves=data.source.observations().leaf_count();report.eligible_loci=data.rows.size();report.prepared=true;
  report.raw_eligible_loci=data.raw_eligible_loci;report.metadata_excluded_loci=data.metadata_excluded_loci;
  report.whole_locus=true;report.max_whole_leaves=data.max_whole_leaves;report.max_whole_nodes=data.max_whole_nodes;
  meter work{limits,report.work,report.cancelled,err};
  const auto excluded=[&](const state::row& row,bool& matched) noexcept {
    matched=false;
    for(size_t i=0;i<used_count;++i){
      if(!work.take())return false;
      const auto& history=used[i];
      if(history.count!=row.part_leaves)continue;
      auto cursor=data.source.begin_clade(row.cut);bool equal=true;
      for(size_t member=0;member<history.count;++member){
        if(!work.take())return false;
        uint64_t rank{};
        if(!data.source.next_clade(cursor,rank))
          return fail(err,errc::invalid_graph,row.cut,"RS whole locus has fewer members than its metadata");
        if(rank!=history.members[member]){equal=false;break;}
      }
      if(equal){
        if(!work.take())return false;
        uint64_t extra{};
        if(data.source.next_clade(cursor,extra))
          return fail(err,errc::invalid_graph,row.cut,"RS whole locus has more members than its metadata");
        matched=true;return true;
      }
    }
    return true;
  };
  const bool completed=[&]() noexcept {
    const auto scan_begin=report.work;
    const bool scanned=[&]() noexcept {
      if(!work.take())return false;
      if(report.classes>limits.max_classes)
        return fail(err,errc::resource_limit,report.classes,"RS whole locus selection class limit reached");
      if((used_count&&!used)||used_count>__SIZE_MAX__/sizeof(rs_locus_member_view))
        return fail(err,errc::invalid_graph,used_count,"RS whole locus history span is invalid");
      // Validate every history row, including rows outside this index's band,
      // before the first selection draw. Borrowed ranks are never normalized.
      for(size_t i=0;i<used_count;++i){
        if(!work.take())return false;
        const auto& history=used[i];
        if(!history.members||!history.count||history.count>report.logical_leaves||
           history.count>__SIZE_MAX__/sizeof(uint64_t))
          return fail(err,errc::invalid_graph,i,"RS whole locus history member span is invalid");
        for(size_t member=0;member<history.count;++member){
          if(!work.take())return false;
          if(history.members[member]>=report.logical_leaves||
             (member&&history.members[member-1]>=history.members[member]))
            return fail(err,errc::invalid_graph,i,"RS whole locus history ranks must be sorted unique logical names");
        }
      }
      uint64_t remaining{},removed{};
      for(const auto& row:data.rows){
        if(!work.take())return false;
        bool matched{};if(!excluded(row,matched))return false;
        if(matched)++removed;else ++remaining;
      }
      if(!work.take(0))return false;
      report.remaining_loci=remaining;report.excluded_used_loci=removed;return true;
    }();
    report.scan_work=report.work-scan_begin;
    if(!scanned)return false;
    if(!report.remaining_loci){report.no_eligible=true;return true;}
    uint64_t ordinal{};const auto draw_begin=report.work;
    const bool drawn=work.take()&&rs_spr_detail::draw_ordinal(rng_state,report.remaining_loci,ordinal,
      report.rng_draws,report.final_rng_state,work);
    report.draw_work=report.work-draw_begin;
    if(!drawn)return false;
    const auto select_begin=report.work;
    const bool selected=[&]() noexcept {
      for(size_t i=0;i<data.rows.size();++i){
        if(!work.take())return false;
        const auto& row=data.rows[i];bool matched{};
        if(!excluded(row,matched))return false;
        if(matched)continue;
        if(ordinal){--ordinal;continue;}
        if(!work.take(0))return false;
        report.selected_ordinal=i;report.selected_cut=row.cut;report.part_leaves=row.part_leaves;
        report.child_leaves[0]=row.child_leaves[0];report.child_leaves[1]=row.child_leaves[1];return true;
      }
      return fail(err,errc::invalid_graph,ordinal,"RS unseen whole locus ordinal disagrees with its counted domain");
    }();
    report.select_work=report.work-select_begin;
    return selected&&work.take(0);
  }();
  report.final_rng_state=rng_state;
  if(!completed){
    report.status=err.code==errc::resource_limit?rs_status::incomplete:
      err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
    report.selected_ordinal=report.selected_cut=none;report.part_leaves=0;
    report.child_leaves[0]=report.child_leaves[1]=0;
    report.completed=report.no_eligible=report.selected=false;return false;
  }
  report.status=rs_status::complete;report.completed=true;report.selected=!report.no_eligible;return true;
}

bool rs_locus_selection_index::select_pair(uint64_t& rng_state,uint64_t& slot,rs_context_limits limits,
    rs_locus_selection_metrics& report,error& err) const noexcept {
  slot=none;err={};
  if(!data_||!data_->canonical||data_->whole){report={};report.status=rs_status::invalid;
    return fail(err,errc::invalid_graph,0,"RS paired selection needs a canonical locus index");}
  if(!select(rng_state,limits,report,err)||report.no_eligible)return report.completed;
  meter work{limits,report.work,report.cancelled,err};const auto before=report.work;
  uint64_t admitted[2]{},count{};
  for(uint64_t side=0;side<2;++side){
    if(!work.take())break;
    const auto leaves=report.child_leaves[side];
    if(leaves<=data_->max_child_leaves&&leaves<=data_->max_child_nodes/2+data_->max_child_nodes%2)
      admitted[count++]=side;
  }
  uint64_t ordinal{};
  const bool completed=err.code==errc::none&&count&&work.take()&&
    rs_spr_detail::draw_ordinal(rng_state,count,ordinal,report.rng_draws,report.final_rng_state,work)&&work.take(0);
  report.draw_work+=report.work-before;report.final_rng_state=rng_state;
  if(!completed){
    if(err.code==errc::none)fail(err,errc::invalid_graph,0,"RS paired locus has no admitted child");
    report.status=err.code==errc::resource_limit?rs_status::incomplete:rs_status::invalid;
    report.completed=report.selected=report.no_eligible=false;return false;
  }
  slot=admitted[ordinal];return true;
}

bool rs_spr_detail::preserves_clades(uint64_t a,uint64_t b,uint64_t cut,uint64_t target,
    const uint64_t* enter,const uint64_t* leave) noexcept {
  const auto inside=[&](uint64_t node,uint64_t root) noexcept {
    return enter[size_t(root)]<=enter[size_t(node)]&&enter[size_t(node)]<leave[size_t(root)];
  };
  return (a==none||inside(target,a))&&(b==none||inside(cut,b));
}

struct rs_locus_protection::state {
  rs_fold source;fixed_tree whole;
  buffer<uint64_t> index,subtree,tin,tout,ancestor;
  buffer<uint8_t> protected_nodes;
  bool ready{};
  explicit state(memory_budget& owner) noexcept:whole{owner},index{owner,true},subtree{owner,true},
    tin{owner,true},tout{owner,true},ancestor{owner,true},protected_nodes{owner,true}{}
  bool inside(uint64_t node,uint64_t root) const noexcept {return tin[size_t(root)]<=tin[size_t(node)]&&tin[size_t(node)]<tout[size_t(root)];}
  bool legal(uint64_t cut,uint64_t target) const noexcept {
    const auto parent=whole.nodes[size_t(cut)].parent;const auto& p=whole.nodes[size_t(parent)];
    const auto a=whole.children[size_t(p.children_begin)],b=whole.children[size_t(p.children_begin+1)];
    return target!=parent&&target!=(a==cut?b:a)&&!inside(target,cut);
  }
  bool preserves(uint64_t cut,uint64_t target) const noexcept {
    const auto a=ancestor[size_t(cut)],b=ancestor[size_t(target)];
    return rs_spr_detail::preserves_clades(a,b,cut,target,tin.data(),tout.data());
  }
};

rs_locus_protection::~rs_locus_protection(){if(data_){data_->~state();memory_->deallocate(data_);}}

bool rs_locus_protection::initialize(const rs_fold& source,const uint64_t* cuts,size_t count,
    rs_context_limits limits,rs_locus_protection_metrics& report,error& err) noexcept {
  report={};report.protected_requested=count;
  if(attempted_){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS protection initialized twice");}
  attempted_=true;
  if(!source.fixed_storage()){report.status=rs_status::unsupported;
    return fail(err,errc::unsupported,0,"RS protection needs one fixed carrier");}
  if(!memory_||memory_==source.storage_->memory_||memory_==source.storage_->observation_owner_->memory_||(count&&!cuts)){
    report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS protection needs private query and current cut span");}
  meter work{limits,report.work,report.cancelled,err};
  const auto copied=[&](uint64_t bytes) noexcept {
    if(!checked_add(report.source_copy_bytes,bytes,report.source_copy_bytes))return fail(err,errc::overflow,0,"RS protection copies overflow");
    memory_->note_copy(bytes);return true;
  };
  const bool completed=[&]() noexcept {
    // State creation and final pin/owner retirement are admitted together.
    if(!work.take(2))return false;
    if(source.observations().class_count()>limits.max_classes)
      return fail(err,errc::resource_limit,source.observations().class_count(),"RS protection class limit reached");
    auto* allocation=memory_->allocate(sizeof(state),err);if(!allocation)return false;
    data_=::new(allocation) state{*memory_};auto& data=*data_;
    if(!data.source.share_from(source,err))return false;
    report.pinned=true;if(!copied(sizeof(rs_fold*)))return false;
    const auto n=source.node_count();report.nodes=n;
    const auto topology_begin=report.work;
    const bool compiled=[&]() noexcept {
      if(!n||source.root()>=n)return fail(err,errc::invalid_graph,source.root(),"RS protection root is unavailable");
      if(n>__SIZE_MAX__)return fail(err,errc::overflow,n,"RS protection source extent overflows");
      if(!data.index.resize(size_t(n),err)||!data.subtree.resize(size_t(n),err)||
         !data.tin.resize(size_t(n),err)||!data.tout.resize(size_t(n),err)||!data.ancestor.resize(size_t(n),err)||
         !data.protected_nodes.resize(size_t(n),err))return false;
      for(size_t i=0;i<size_t(n);++i){
        if(!work.take())return false;
        data.index[i]=data.tin[i]=data.tout[i]=data.ancestor[i]=none;data.protected_nodes[i]=0;
      }
      if(!data.whole.nodes.push({source.root(),none,none,0,0,false},err)||!copied(sizeof(rs_context_detail::fixed_node)))return false;
      data.index[size_t(source.root())]=0;data.whole.cut=0;
      for(size_t id=0;id<data.whole.nodes.size();++id){
        if(!work.take())return false;
        const auto source_id=data.whole.nodes[id].source;const auto* node=source.node(source_id);
        if(!node)return fail(err,errc::invalid_graph,source_id,"RS protection source form is unavailable");
        data.whole.nodes[id].logical_leaf=node->logical_leaf;data.whole.nodes[id].children_begin=data.whole.children.size();
        if(node->logical_leaf==none){
          uint64_t child[2]{};if(!children(source,source_id,child,work))return false;
          for(unsigned s=0;s<2;++s){
            if(!work.take())return false;
            if(child[s]>=n||data.index[size_t(child[s])]!=none||data.whole.nodes.size()>=n)
              return fail(err,errc::invalid_graph,child[s],"RS protection source repeats a reachable form");
            const auto local=data.whole.nodes.size();
            if(!data.whole.nodes.push({child[s],id,none,0,0,false},err)||!copied(sizeof(rs_context_detail::fixed_node))||
               !data.whole.children.push(local,err)||!copied(sizeof(uint64_t)))return false;
            data.index[size_t(child[s])]=local;
          }
          data.whole.nodes[id].child_count=2;
        }else if(node->partition_count||node->logical_leaf>=source.observations().leaf_count())
          return fail(err,errc::invalid_graph,source_id,"RS protection terminal is invalid");
      }
      if(data.whole.nodes.size()!=n)return fail(err,errc::invalid_graph,n,"RS protection carrier has unreachable forms");
      for(size_t id=data.whole.nodes.size();id-- >0;){
        if(!work.take())return false;
        uint64_t total=1;const auto& node=data.whole.nodes[id];
        for(uint64_t c=0;c<node.child_count;++c){
          if(!work.take())return false;
          const auto child=data.whole.children[size_t(node.children_begin+c)];
          if(child<=id||child>=n||data.whole.nodes[size_t(child)].parent!=id||!checked_add(total,data.subtree[size_t(child)],total))
            return fail(err,errc::invalid_graph,node.source,"RS protection subtree is invalid");
        }
        data.subtree[id]=total;
      }
      return work.take(0);
    }();
    report.topology_work=report.work-topology_begin;if(!compiled)return false;
    const auto validation_begin=report.work;
    const bool validated=[&]() noexcept {
      for(size_t p=0;p<count;++p){
        if(!work.take())return false;
        if(cuts[p]>=n||data.index[size_t(cuts[p])]==none)
          return fail(err,errc::invalid_graph,p,"RS protection cut is not current and reachable");
        const auto local=data.index[size_t(cuts[p])];
        if(!data.protected_nodes[size_t(local)]){data.protected_nodes[size_t(local)]=1;++report.protected_unique;}
      }
      return work.take(0);
    }();
    report.validation_work=report.work-validation_begin;if(!validated)return false;
    const auto euler_begin=report.work;
    const bool indexed=[&]() noexcept {
      struct frame {uint64_t node{},next{};};buffer<frame> pending{*memory_,true};
      if(!pending.push({0,0},err)||!copied(sizeof(frame)))return false;
      uint64_t clock=1;data.tin[0]=0;
      while(!pending.empty()){
        if(!work.take())return false;
        auto& current=pending[pending.size()-1];const auto& node=data.whole.nodes[size_t(current.node)];
        if(current.next<node.child_count){
          const auto parent=current.node;const auto child=data.whole.children[size_t(node.children_begin+current.next++)];
          if(data.tin[size_t(child)]!=none)return fail(err,errc::invalid_graph,child,"RS protection Euler traversal repeats a form");
          data.ancestor[size_t(child)]=data.protected_nodes[size_t(parent)]?parent:data.ancestor[size_t(parent)];
          data.tin[size_t(child)]=clock++;
          if(!pending.push({child,0},err)||!copied(sizeof(frame)))return false;
        }else{data.tout[size_t(current.node)]=clock;pending.pop();}
      }
      if(clock!=n)return fail(err,errc::invalid_graph,clock,"RS protection Euler traversal is incomplete");
      return work.take(0);
    }();
    report.euler_work=report.work-euler_begin;if(!indexed)return false;
    data.ready=true;return true;
  }();
  report.completed=completed;
  report.status=completed?rs_status::complete:err.code==errc::resource_limit?rs_status::incomplete:
    err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
  return completed;
}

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
    return eligible_locus(*this,id,min_leaves,max_leaves,accepted,child_counts,work);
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
    const bool drawn=work.take()&&rs_spr_detail::draw_ordinal(rng_state,report.eligible_loci,report.selected_ordinal,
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
      if(!work.take()||!rs_spr_detail::draw_ordinal(rng_state,report.eligible_moves[slot],report.selected_ordinal,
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

bool rs_fold::spr_locus_preserving_materialize_from(const rs_locus_protection& protection,uint64_t anchor,
    uint64_t preferred_slot,uint64_t& rng_state,const load_options& output,memory_budget& query,
    rs_context_limits limits,rs_locus_preserving_metrics& report,error& err) noexcept {
  report={};auto& base=report.proposal;base.anchor_cut=anchor;base.initial_rng_state=base.final_rng_state=rng_state;
  if(attempted_){base.status=report.status=rs_status::invalid;
    return fail(err,errc::invalid_graph,0,"RS preserving proposal output initialized twice");}
  attempted_=true;
  if(!protection.data_||!protection.data_->ready){base.status=report.status=rs_status::invalid;
    return fail(err,errc::invalid_graph,0,"RS preserving proposal needs a complete protection index");}
  const auto& data=*protection.data_;const auto& source=data.source;
  if(&query!=protection.memory_||!output.memory||output.memory==&query||
     output.memory==source.storage_->memory_||output.memory==source.storage_->observation_owner_->memory_){
    base.status=report.status=rs_status::invalid;
    return fail(err,errc::invalid_graph,0,"RS preserving proposal needs the index query and private output");
  }
  base.classes=source.observations().class_count();base.sites=source.observations().site_count();
  base.logical_leaves=source.observations().leaf_count();meter work{limits,base.work,base.cancelled,err};
  rs_envelope_limits emit_limits{.work=limits.work,.max_classes=limits.max_classes,.tile_classes=limits.tile_classes,
    .cancellation=limits.cancellation,.retain_rows=false};
  rs_envelope_detail::meter emit_work{emit_limits,base.work,base.cancelled,err};
  const auto copied=[&](uint64_t bytes) noexcept {
    if(!checked_add(report.source_copy_bytes,bytes,report.source_copy_bytes))return fail(err,errc::overflow,0,"RS preserving proposal copies overflow");
    query.note_copy(bytes);return true;
  };
  const auto preserves=[&](uint64_t cut,uint64_t target,bool& accepted) noexcept {
    if(!work.take())return false;
    ++report.filter_work;accepted=data.preserves(cut,target);return true;
  };
  const bool completed=[&]() noexcept {
    if(!work.take())return false;
    if(preferred_slot>1||!limits.tile_classes)return fail(err,errc::invalid_graph,preferred_slot,"RS preserving slot or tile width is invalid");
    if(base.classes>limits.max_classes)return fail(err,errc::resource_limit,base.classes,"RS preserving class limit reached");
    if(output.root_boundary.storage||output.root_boundary.genome.id||output.root_boundary.genome.count)
      return fail(err,errc::unsupported,0,"RS preserving proposal retains the original fixed-reference UA");
    if(anchor==source.root()||anchor>=source.node_count())
      return fail(err,errc::unsupported,anchor,"RS preserving anchor must be proper and internal");
    uint64_t anchor_children[2]{};if(!children(source,anchor,anchor_children,work))return false;
    base.slot_roots[0]=anchor_children[0];base.slot_roots[1]=anchor_children[1];
    const uint64_t roots[]{data.index[size_t(anchor_children[0])],data.index[size_t(anchor_children[1])]};
    buffer<uint64_t> slot_nodes[]{buffer<uint64_t>{query,true},buffer<uint64_t>{query,true}};
    buffer<uint64_t> counts{query,true};
    const auto prepare_begin=base.work;
    const bool prepared=[&]() noexcept {
      if(!counts.resize(size_t(source.node_count()),err))return false;
      // Once-only original-source-ID lists bound pair scans to each selected
      // child. Neither BFS locals nor source IDs are used as subtree ranges.
      for(uint64_t id=0;id<source.node_count();++id){
        if(!work.take())return false;
        const auto local=data.index[size_t(id)];
        for(unsigned s=0;s<2;++s)if(data.inside(local,roots[s])){
          if(!slot_nodes[s].push(id,err)||!copied(sizeof(uint64_t)))return false;
        }
      }
      const auto count_begin=base.work;
      const bool counted=[&]() noexcept {
        for(unsigned s=0;s<2;++s){
          for(const auto cut_id:slot_nodes[s]){
            if(!work.take())return false;
            const auto cut=data.index[size_t(cut_id)];if(cut==roots[s])continue;
            uint64_t raw{},accepted{};
            for(const auto target_id:slot_nodes[s]){
              if(!work.take())return false;
              ++report.tested_pairs;const auto target=data.index[size_t(target_id)];
              if(!data.legal(cut,target))continue;
              if(!checked_add(raw,1,raw))return fail(err,errc::overflow,cut_id,"RS preserving raw pair count overflows");
              bool allowed{};if(!preserves(cut,target,allowed))return false;
              if(allowed){
                if(!checked_add(accepted,1,accepted)||!checked_add(report.accepted_pairs,1,report.accepted_pairs))
                  return fail(err,errc::overflow,cut_id,"RS preserving pair count overflows");
              }
            }
            const auto total=data.subtree[size_t(roots[s])],pruned=data.subtree[size_t(cut)];
            if(pruned>total||total-pruned<2||raw!=total-pruned-2)
              return fail(err,errc::invalid_graph,cut_id,"RS preserving raw domain disagrees with held legality");
            counts[size_t(cut_id)]=accepted;
            if(!checked_add(base.eligible_moves[s],raw,base.eligible_moves[s])||
               !checked_add(report.preserving_moves[s],accepted,report.preserving_moves[s]))
              return fail(err,errc::overflow,cut_id,"RS preserving child-domain count overflows");
          }
        }
        return work.take(0);
      }();
      report.count_work=base.work-count_begin;return counted;
    }();
    base.prepare_work=base.work-prepare_begin;if(!prepared)return false;
    base.prepared=report.raw_counts_completed=report.counts_completed=true;
    if(!base.eligible_moves[0]&&!base.eligible_moves[1]){report.raw_empty=base.no_eligible=true;return work.take(0);}
    if(!report.preserving_moves[0]&&!report.preserving_moves[1]){report.no_preserving_pair=true;return work.take(0);}
    const auto slot=report.preserving_moves[preferred_slot]?preferred_slot:1-preferred_slot;base.selected_slot=slot;
    const auto draw_begin=base.work;
    const bool selected=[&]() noexcept {
      if(!work.take()||!rs_spr_detail::draw_ordinal(rng_state,report.preserving_moves[slot],report.selected_preserving_ordinal,
          base.rng_draws,base.final_rng_state,work))return false;
      const auto select_begin=base.work;
      const bool found=[&]() noexcept {
        auto ordinal=report.selected_preserving_ordinal;uint64_t selected=none,raw_offset{};
        for(const auto cut_id:slot_nodes[slot]){
          if(!work.take())return false;
          const auto cut=data.index[size_t(cut_id)];if(cut==roots[slot])continue;
          if(ordinal<counts[size_t(cut_id)]){selected=cut;base.selected_cut=cut_id;break;}
          ordinal-=counts[size_t(cut_id)];
          if(!checked_add(raw_offset,data.subtree[size_t(roots[slot])]-data.subtree[size_t(cut)]-2,raw_offset))
            return fail(err,errc::overflow,cut_id,"RS preserving raw rank overflows");
        }
        if(selected==none)return fail(err,errc::invalid_graph,report.selected_preserving_ordinal,"RS preserving selected cut is unavailable");
        rs_spr_detail::cut_tree residual{query};
        if(!rs_spr_detail::prepare_cut(data.whole,selected,residual,work))return false;
        uint64_t raw{},accepted{};
        for(const auto target_id:slot_nodes[slot]){
          if(!work.take())return false;
          const auto target=data.index[size_t(target_id)];const bool legal=data.legal(selected,target);
          const bool retained=target_id!=residual.bridge&&residual.residual_index[size_t(target_id)]!=none;
          if(legal!=retained)return fail(err,errc::invalid_graph,target_id,"RS preserving residual disagrees with held legality");
          if(!legal)continue;
          bool allowed{};if(!preserves(selected,target,allowed))return false;
          if(allowed){
            if(accepted==ordinal){
              base.selected_target=target_id;
              if(!checked_add(raw_offset,raw,base.selected_ordinal))return fail(err,errc::overflow,target_id,"RS preserving raw ordinal overflows");
            }
            ++accepted;
          }
          ++raw;
        }
        if(accepted!=counts[size_t(base.selected_cut)]||
           raw!=data.subtree[size_t(roots[slot])]-data.subtree[size_t(selected)]-2||base.selected_target==none)
          return fail(err,errc::invalid_graph,base.selected_cut,"RS preserving selected domain is inconsistent");
        return work.take(0);
      }();
      report.select_work=base.work-select_begin;return found;
    }();
    base.draw_work=base.work-draw_begin;if(!selected)return false;
    rs_joint_metrics emitted{};const auto emit_begin=base.work;
    const bool materialized=[&]() noexcept {
      rs_materialize_detail::tree chosen{query};
      return rs_spr_detail::snapshot(data.whole,base.selected_cut,base.selected_target,chosen,query,work)&&
        emit_fixed_tree(source,chosen,output,query,emit_work,emitted,rs_normalization::explicit_binary,err)&&
        check_domain(source,anchor,anchor_children,*this,slot,query,work);
    }();
    base.emit_work=base.work-emit_begin;base.materialized_nodes=emitted.materialized_nodes;
    base.materialized_clade_members=emitted.materialized_clade_members;base.topology_copy_bytes=emitted.topology_copy_bytes;
    if(!materialized||!work.take(0))return false;
    base.materialized=true;return true;
  }();
  report.work=base.work;base.final_rng_state=rng_state;
  if(!completed){
    release_backing(storage_);storage_=nullptr;
    report.raw_empty=report.no_preserving_pair=false;base.no_eligible=base.materialized=false;
  }
  base.completed=report.completed=completed;
  base.status=report.status=completed?rs_status::complete:err.code==errc::resource_limit?rs_status::incomplete:
    err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
  return completed;
}
} // namespace ogi_phylo
