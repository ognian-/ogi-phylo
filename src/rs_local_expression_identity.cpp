#include "rs_local_expression_identity_internal.hpp"
#include "rs_local_expression_internal.hpp"
#include "rs_envelope_internal.hpp"
#include <ogi/external_id_index.hpp>

namespace ogi_phylo::rs_local_expression_identity_detail {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
using meter=rs_envelope_detail::meter;
uint64_t hash(uint64_t members,uint64_t rank) noexcept {
  const auto mixed=members*uint64_t{0x9e3779b97f4a7c15ULL};
  return mixed^(rank+uint64_t{0x517cc1b727220a95ULL}+(mixed<<6)+(mixed>>2));
}
bool index_failure(ogi::external_id_index_errc reason,meter& work) noexcept {
  if(reason==ogi::external_id_index_errc::visitor_rejected)return false;
  return fail(work.err,reason==ogi::external_id_index_errc::extent_overflow?errc::overflow:errc::invalid_graph,
    0,"current expression identity index is invalid");
}
}

bool binding::candidate(uint64_t members,uint64_t rank,uint64_t& out,meter& work) const noexcept {
  out=none;
  struct request {const binding& source;uint64_t members{},rank{};meter& work;};
  request context{*this,members,rank,work};
  const auto found=ogi::probe_external_ids({index_.data(),index_.size()},hash(members,rank),
    {&context,[](void* raw,uint64_t id) noexcept {
      auto& q=*static_cast<request*>(raw);using action=ogi::external_id_index_action;
      if(!q.work.take())return action::reject;
      if(!id)return action::next;
      if(id-1>=q.source.clades_.size()){
        fail(q.work.err,errc::invalid_graph,id,"current expression identity row is absent");return action::reject;
      }
      const auto& row=q.source.clades_[size_t(id-1)];
      return row.members==q.members&&row.minimum_rank==q.rank?action::match:action::next;
    }});
  if(!found)return index_failure(found.error(),work);
  if(found->id)out=found->id-1;
  return true;
}

bool binding::prepare(meter& work) noexcept {
  if(attempted_)return fail(work.err,errc::invalid_graph,0,"current expression identity preparation is unavailable");
  attempted_=true;
  if(!work.take())return false;
  const auto nodes=current_.node_count();
  if(&memory_==&bank_.memory||!current_.usable()||!postorder_||!count_||count_>nodes||nodes>__SIZE_MAX__)
    return fail(work.err,errc::invalid_graph,0,"current expression identity sources are invalid");
  uint64_t required{};
  if(!checked_mul(count_,2,required)||required>__SIZE_MAX__)
    return fail(work.err,errc::overflow,count_,"current expression identity index extent overflows");
  size_t capacity=1;
  while(capacity<required){
    if(!work.take())return false;
    if(capacity>__SIZE_MAX__/2)return fail(work.err,errc::overflow,count_,"current expression identity index capacity overflows");
    capacity*=2;
  }
  if(!work.take()||!clades_.resize(size_t(nodes),work.err)||!index_.resize(capacity,work.err)||
     !matches_.reserve(bank_.nodes.size(),work.err))return false;
  for(size_t n=0;n<count_;++n){
    if(!work.take())return false;
    const auto id=postorder_[n];const auto* node=current_.node(id);
    if(id>=clades_.size()||!node||clades_[size_t(id)].members)
      return fail(work.err,errc::invalid_graph,id,"current expression identity traversal is invalid");
    clade row{};
    if(node->logical_leaf!=none){
      if(node->partition_count||node->logical_leaf>=current_.observations().leaf_count())
        return fail(work.err,errc::invalid_graph,id,"current expression identity leaf is invalid");
      row.members=1;row.minimum_rank=node->logical_leaf;
    }else{
      const auto* part=node->partition_count==1?current_.partition(node->partitions_begin):nullptr;
      if(!part||part->slot_count!=2)return fail(work.err,errc::invalid_graph,id,"current expression identity form is not binary");
      uint64_t children[2]{};
      for(unsigned side=0;side<2;++side){
        if(!work.take())return false;
        const auto* slot=current_.slot(part->slots_begin+side);
        if(!slot||slot->alternative_count!=1)return fail(work.err,errc::invalid_graph,id,"current expression identity child has alternatives");
        children[side]=current_.alternative(slot->alternatives_begin);
        if(children[side]>=id||children[side]>=clades_.size()||!clades_[size_t(children[side])].members)
          return fail(work.err,errc::invalid_graph,id,"current expression identity child order is invalid");
      }
      auto left=children[0],right=children[1];
      if(clades_[size_t(left)].minimum_rank>clades_[size_t(right)].minimum_rank){const auto old=left;left=right;right=old;}
      if(clades_[size_t(left)].minimum_rank==clades_[size_t(right)].minimum_rank||
         !checked_add(clades_[size_t(left)].members,clades_[size_t(right)].members,row.members)||row.members==none)
        return fail(work.err,errc::invalid_graph,id,"current expression identity child geometry differs");
      row.minimum_rank=clades_[size_t(left)].minimum_rank;row.left=left;row.right=right;
    }
    if(row.members!=node->clade.count)return fail(work.err,errc::invalid_graph,id,"current expression identity member count differs");
    clades_[size_t(id)]=row;memory_.note_copy(sizeof(row));
    uint64_t previous{};
    if(!candidate(row.members,row.minimum_rank,previous,work))return false;
    if(previous!=none)return fail(work.err,errc::invalid_graph,id,"current expression identity clade key is ambiguous");
    // The same exact probe finds a vacant slot. Only its synchronous callback
    // performs bounded collision comparisons; zero-initialization is admission.
    struct insertion {meter& work;};insertion context{work};
    const auto slot=ogi::probe_external_ids({index_.data(),index_.size()},hash(row.members,row.minimum_rank),
      {&context,[](void* raw,uint64_t) noexcept {
        return static_cast<insertion*>(raw)->work.take()?ogi::external_id_index_action::next:ogi::external_id_index_action::reject;
      }});
    if(!slot)return index_failure(slot.error(),work);
    index_[slot->slot]=id+1;memory_.note_copy(sizeof(uint64_t));
  }
  for(size_t id=0;id<bank_.nodes.size();++id){
    if(!work.take())return false;
    const auto& node=bank_.nodes[id];uint64_t actual=none,matched=none;
    if(node.children_begin>bank_.edges.size()||node.child_count>bank_.edges.size()-node.children_begin)
      return fail(work.err,errc::invalid_graph,id,"current expression identity edge range is invalid");
    if(node.members&&!candidate(node.members,node.minimum_rank,actual,work))return false;
    const auto child=[&](uint64_t ordinal,uint64_t& result) noexcept {
      if(!work.take())return false;
      const auto target=bank_.edges[size_t(node.children_begin+ordinal)];
      if(target>=id)return fail(work.err,errc::invalid_graph,id,"current expression identity dependency order is invalid");
      result=matches_[size_t(target)];return true;
    };
    if(node.kind==rs_induced_node_kind::empty){
      if(node.child_count||node.members)return fail(work.err,errc::invalid_graph,id,"current expression identity epsilon is invalid");
    }else if(node.kind==rs_induced_node_kind::leaf){
      if(node.child_count)return fail(work.err,errc::invalid_graph,id,"current expression identity expression leaf has children");
      if(actual!=none&&current_.node(actual)->logical_leaf==node.logical_leaf)matched=actual;
    }else if(node.kind==rs_induced_node_kind::product){
      if(node.child_count!=2)return fail(work.err,errc::invalid_graph,id,"current expression identity product is not binary");
      uint64_t left{},right{};if(!child(0,left)||!child(1,right))return false;
      if(actual!=none&&left!=none&&right!=none&&clades_[size_t(actual)].left==left&&clades_[size_t(actual)].right==right)
        matched=actual;
    }else if(node.kind==rs_induced_node_kind::choice){
      if(node.child_count<2)return fail(work.err,errc::invalid_graph,id,"current expression identity choice is not normalized");
      for(uint64_t a=0;a<node.child_count;++a){uint64_t alternative{};
        if(!child(a,alternative))return false;
        if(actual!=none&&alternative==actual)matched=actual;
      }
    }else return fail(work.err,errc::invalid_graph,id,"current expression identity expression kind is invalid");
    if(!work.take()||!matches_.push(matched,work.err))return false;
    memory_.note_copy(sizeof(matched));
  }
  if(!work.take(0))return false;
  ready_=true;return true;
}

bool binding::match(uint64_t expression,uint64_t actual,bool& out,meter& work) noexcept {
  out=false;
  if(!work.take())return false;
  if(expression>=bank_.nodes.size()||actual>=current_.node_count())
    return fail(work.err,errc::invalid_graph,expression,"current expression identity selection is unavailable");
  if(!ready_&&!prepare(work))return false;
  if(!clades_[size_t(actual)].members)return fail(work.err,errc::invalid_graph,actual,"current expression identity clade is unreachable");
  if(!work.take(0))return false;
  out=matches_[size_t(expression)]==actual;return true;
}
}
