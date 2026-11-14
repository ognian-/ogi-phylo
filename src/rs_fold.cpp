#include "rs_fold_internal.hpp"
#include "rs_locus_trajectory_internal.hpp"
#include "rs_local_contributor_ownership.hpp"
#include "rs_context_internal.hpp"
#include <ogi/fallible_sort_u64.hpp>
#include <ogi/intrusive_ref_count.hpp>

namespace ogi_phylo {
memory_budget* rs_locus_trajectory_detail::access::backing_memory(const rs_fold& value) noexcept {
  return value.storage_?value.storage_->memory_:nullptr;
}
bool rs_locus_trajectory_detail::access::observe_backings(const rs_fold* const* roots,size_t count,
    memory_budget& query,buffer<rs_local_contributor_detail::backing_record>& out,rs_context_limits limits,
    uint64_t& work_count,bool& cancelled,error& err) noexcept {
  out.clear();rs_context_detail::meter work{limits,work_count,cancelled,err};
  if((count&&!roots)||!work.take(0))return err.code!=errc::none?false:
    fail(err,errc::invalid_graph,0,"RS backing observation roots are invalid");
  buffer<const rs_fold::backing*> pending{query,true};
  for(size_t i=0;i<count;++i){
    if(!work.take()||!roots[i]||!roots[i]->usable())return err.code!=errc::none?false:
      fail(err,errc::invalid_graph,i,"RS backing observation root is unavailable");
    if(!pending.push(roots[i]->storage_.get(),err))return false;
    query.note_copy(sizeof(rs_fold::backing*));
  }
  while(!pending.empty()){
    if(!work.take())return false;
    const auto* value=pending[pending.size()-1];pending.pop();bool seen{};
    for(const auto& prior:out){if(!work.take())return false;if(prior.identity==value){seen=true;break;}}
    if(seen)continue;
    if(!value||!value->ready_||value->memory_==&query)
      return fail(err,errc::invalid_graph,0,"RS backing observation aliases a provider or unavailable owner");
    rs_local_contributor_detail::backing_record row{};row.identity=value;row.provider=value->memory_;
    row.references=value->references_;row.nodes=value->nodes_.size();row.partitions=value->partitions_.size();
    row.slots=value->slots_.size();row.alternatives=value->alternatives_.size();
    row.topology_bearing=row.nodes||row.partitions||row.slots||row.alternatives||
      value->root_partitions_.size()||value->slot_keys_.size()||value->qualified_alternatives_.size();
    row.observation_delegate=value->observation_owner_==value;
    row.provider_owned_bytes=value->memory_->current();
    const auto capacity=[&](uint64_t n,uint64_t size) noexcept {
      uint64_t bytes{};return checked_mul(n,size,bytes)&&checked_add(row.record_capacity_bytes,bytes,row.record_capacity_bytes);
    };
    if(!capacity(value->nodes_.capacity(),sizeof(rs_fold_node))||!capacity(value->partitions_.capacity(),sizeof(rs_fold_partition))||
       !capacity(value->slots_.capacity(),sizeof(rs_fold_slot))||!capacity(value->alternatives_.capacity(),sizeof(uint64_t))||
       !capacity(value->root_partitions_.capacity(),sizeof(rs_partition_ref))||!capacity(value->slot_keys_.capacity(),sizeof(rs_clade_ref))||
       !capacity(value->qualified_alternatives_.capacity(),sizeof(rs_form_ref)))
      return fail(err,errc::overflow,0,"RS backing record capacity overflows");
    if(!out.push(row,err))return false;
    query.note_copy(sizeof(row));
    // Reverse push preserves left-before-right observation without changing
    // any owning reference; caller roots/providers remain pinned through call.
    for(unsigned side=2;side-- >0;)if(value->parents_[side]){
      if(!work.take()||!pending.push(value->parents_[side].get(),err))return false;
      query.note_copy(sizeof(rs_fold::backing*));
    }
  }
  return work.take(0);
}
namespace {
bool consume(rs_limits limits,rs_fold_metrics& report,uint64_t count,error& err) noexcept {
  if(count>limits.max_work-report.work)return fail(err,errc::resource_limit,report.work,"RS fold work limit reached");
  report.work+=count;return true;
}
rs_status failure_status(const error& err) noexcept {
  return err.code==errc::resource_limit?rs_status::incomplete:err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
}
}
rs_fold::~rs_fold(){storage_.clear();}
bool rs_fold::backing_policy::try_retain(backing* owner) noexcept {
  return ogi::confined_ref_count_ops::try_retain(owner->references_);
}
void rs_fold::backing_policy::release(backing* owner) noexcept {
  if(!ogi::confined_ref_count_ops::release_last(owner->references_))return;
  // Child resources retire before either parent, in left/right order. Detach
  // the handles so member destruction cannot release them early.
  auto left=ogi::move(owner->parents_[0]);auto right=ogi::move(owner->parents_[1]);
  auto* memory=owner->memory_;owner->~backing();memory->deallocate(owner);
  // Union construction caps retained depth at64, independent of caller caps.
  left.clear();right.clear();
}
bool rs_fold::usable() const noexcept{return storage_&&storage_->ready_;}
bool rs_fold::fixed_storage() const noexcept{return usable()&&!storage_->union_root_;}
uint64_t rs_fold::root() const noexcept{return fixed_storage()?storage_->root_:__UINT64_MAX__;}
const rs_fold_metrics& rs_fold::metrics() const noexcept{return storage_?storage_->metrics_:unavailable_metrics_;}
const rs_tree& rs_fold::observations() const noexcept{return storage_&&storage_->observation_owner_?storage_->observation_owner_->observations_:unavailable_observations_;}
uint64_t rs_fold::node_count() const noexcept{return fixed_storage()?storage_->nodes_.size():0;}
uint64_t rs_fold::partition_count() const noexcept{return fixed_storage()?storage_->partitions_.size():0;}
uint64_t rs_fold::slot_count() const noexcept{return fixed_storage()?storage_->slots_.size():0;}
uint64_t rs_fold::alternative_count() const noexcept{return fixed_storage()?storage_->alternatives_.size():0;}
bool rs_fold::shares_backing(const rs_fold& other) const noexcept{return usable()&&other.usable()&&storage_.get()==other.storage_.get();}
uint64_t rs_fold::reference_count() const noexcept{return usable()?storage_->references_:0;}
bool rs_fold::share_from(const rs_fold& source,error& err) noexcept {
  if(attempted_)return fail(err,errc::invalid_graph,0,"RS fold owner initialized twice");
  attempted_=true;
  if(!source.usable())return fail(err,errc::invalid_graph,0,"RS shared source is not ready");
  if(!storage_.try_share_from(source.storage_))return fail(err,errc::overflow,0,"RS immutable backing reference count overflows");
  return true;
}
const rs_fold_node* rs_fold::node(uint64_t id) const noexcept{return fixed_storage()&&id<storage_->nodes_.size()?&storage_->nodes_[size_t(id)]:nullptr;}
const rs_fold_partition* rs_fold::partition(uint64_t id) const noexcept{return fixed_storage()&&id<storage_->partitions_.size()?&storage_->partitions_[size_t(id)]:nullptr;}
const rs_fold_slot* rs_fold::slot(uint64_t id) const noexcept{return fixed_storage()&&id<storage_->slots_.size()?&storage_->slots_[size_t(id)]:nullptr;}
uint64_t rs_fold::alternative(uint64_t id) const noexcept{return fixed_storage()&&id<storage_->alternatives_.size()?storage_->alternatives_[size_t(id)]:__UINT64_MAX__;}
byte_view rs_fold::name(uint64_t rank) const noexcept {
  if(!usable())return {};
  const auto* owner=storage_->observation_owner_;
  return rank<owner->canonical_to_observation_.size()?owner->observations_.name(owner->canonical_to_observation_[size_t(rank)]):byte_view{};
}
bool rs_fold::mask(uint64_t rank,uint64_t site,uint8_t& out,error& err) const noexcept {
  if(!usable()||rank>=storage_->observation_owner_->canonical_to_observation_.size())return fail(err,errc::invalid_graph,rank,"RS fold logical leaf index is invalid");
  const auto* owner=storage_->observation_owner_;
  return owner->observations_.mask(owner->canonical_to_observation_[size_t(rank)],site,out,err);
}
leaf_set_cursor rs_fold::begin_clade(uint64_t form) const noexcept {
  return fixed_storage()&&form<storage_->nodes_.size()?storage_->clades_.begin(storage_->nodes_[size_t(form)].clade):leaf_set_cursor{};
}
bool rs_fold::next_clade(leaf_set_cursor& cursor,uint64_t& rank) const noexcept{return fixed_storage()&&storage_->clades_.next(cursor,rank);}

bool rs_fold::initialize(const graph& source,const load_options& options,rs_limits limits,rs_fold_metrics& report,error& err) noexcept {
  return initialize(source,options,rs_normalization::lexical_left_comb,limits,report,err);
}
bool rs_fold::initialize(const graph& source,const load_options& options,rs_normalization normalization,
    rs_limits limits,rs_fold_metrics& report,error& err) noexcept {
  report={};report.normalization=normalization;
  if(attempted_){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS fold initialized twice");}
  attempted_=true;
  if(normalization!=rs_normalization::lexical_left_comb&&normalization!=rs_normalization::input_order_left_comb){
    report.status=rs_status::unsupported;return fail(err,errc::unsupported,0,"RS fold normalization selector is unsupported");}
  if(!options.memory||options.memory==source.memory){report.status=rs_status::invalid;
    return fail(err,errc::invalid_graph,0,"RS fold needs a distinct private backing budget");}
  // The control record itself keeps this private budget nonempty until the
  // final serial release, including when every named source slot has retired.
  auto* allocation=options.memory->allocate(sizeof(backing),err);
  if(!allocation){report.status=failure_status(err);return false;}
  storage_.reset_adopt(::new(allocation) backing{});storage_->memory_=options.memory;storage_->observation_owner_=storage_.get();storage_->force_collisions_=options.force_hash_collisions;
  const bool completed=[&]() noexcept {
    if(!storage_->observations_.initialize(source,options,limits,report.observations,err)){report.work=report.observations.work;return false;}
    report.work=report.observations.work;storage_->memory_=options.memory;
    storage_->nodes_=buffer<rs_fold_node>{*storage_->memory_};storage_->partitions_=buffer<rs_fold_partition>{*storage_->memory_};
    storage_->slots_=buffer<rs_fold_slot>{*storage_->memory_};storage_->alternatives_=buffer<uint64_t>{*storage_->memory_};
    storage_->canonical_to_observation_=buffer<uint64_t>{*storage_->memory_};
    if(!storage_->pool_.initialize(*storage_->memory_,options.storage,err)||!storage_->clades_.initialize(*storage_->memory_,storage_->pool_,err,options.force_hash_collisions))return false;
    const auto leaf_count=storage_->observations_.leaves_.size();
    if(!storage_->canonical_to_observation_.resize(leaf_count,err)||!storage_->nodes_.reserve(leaf_count,err))return false;
    for(size_t i=0;i<leaf_count;++i)storage_->canonical_to_observation_[i]=i;
    struct name_order {rs_fold* owner;rs_limits limits;rs_fold_metrics* report;error* problem;} names{this,limits,&report,&err};
    const auto compare_names=[](void* opaque,uint64_t left,uint64_t right,int& order) noexcept {
      auto& input=*static_cast<name_order*>(opaque);const auto a=input.owner->storage_->observations_.name(left),b=input.owner->storage_->observations_.name(right);
      const auto common=a.size<b.size?a.size:b.size;order=0;
      for(size_t i=0;i<common;++i){if(!consume(input.limits,*input.report,1,*input.problem))return false;
        if(a.data[i]!=b.data[i]){order=a.data[i]<b.data[i]?-1:1;return true;}}
      order=a.size<b.size?-1:a.size>b.size?1:0;return true;
    };
    if(!ogi::fallible_sort_u64(storage_->canonical_to_observation_.data(),leaf_count,compare_names,&names))return false;
    buffer<uint64_t> observation_to_canonical{*storage_->memory_,true},first_leaf{*storage_->memory_,true},source_forms{*storage_->memory_,true};
    buffer<leaf_set_handle> source_clades{*storage_->memory_,true};
    const auto source_nodes=storage_->observations_.nodes_.size();
    if(!observation_to_canonical.resize(leaf_count,err)||!first_leaf.resize(source_nodes,err)||
       !source_forms.resize(source_nodes,err)||!source_clades.resize(source_nodes,err))return false;
    for(size_t i=0;i<source_nodes;++i){first_leaf[i]=__UINT64_MAX__;source_forms[i]=__UINT64_MAX__;}
    for(size_t rank=0;rank<leaf_count;++rank){
      if(!consume(limits,report,1,err))return false;
      const auto observation=storage_->canonical_to_observation_[rank];observation_to_canonical[size_t(observation)]=rank;
      leaf_set_handle key{};if(!storage_->clades_.singleton(rank,key,err)||!storage_->nodes_.push({key,0,0,rank},err))return false;
    }
    for(size_t i=0;i<leaf_count;++i){const auto id=storage_->observations_.leaves_[i].node;
      if(first_leaf[size_t(id)]==__UINT64_MAX__)first_leaf[size_t(id)]=i;}
    for(const auto physical:storage_->observations_.physical_){
      leaf_set_handle key{};const auto& input=storage_->observations_.nodes_[size_t(physical)];
      for(uint64_t i=0;i<input.names;++i){
        if(!consume(limits,report,1,err))return false;
        const auto rank=observation_to_canonical[size_t(first_leaf[size_t(physical)]+i)];leaf_set_handle joined{};bool overlap{};
        if(!storage_->clades_.unite(key,storage_->nodes_[size_t(rank)].clade,joined,overlap,err))return false;
        if(overlap)return fail(err,errc::invalid_graph,physical,"RS condensed logical clade overlaps");
        key=joined;
      }source_clades[size_t(physical)]=key;
    }
    for(size_t ordinal=storage_->observations_.topological_.size();ordinal-- >0;){
      const auto id=storage_->observations_.topological_[ordinal];if(id==storage_->observations_.ua_)continue;
      const auto& input=storage_->observations_.nodes_[size_t(id)];if(input.names)continue;
      leaf_set_handle key{};for(uint64_t i=0;i<input.children_count;++i){
        if(!consume(limits,report,1,err))return false;
        const auto child=storage_->observations_.children_[size_t(input.children_begin+i)];leaf_set_handle joined{};bool overlap{};
        if(!storage_->clades_.unite(key,source_clades[size_t(child)],joined,overlap,err))return false;
        if(overlap)return fail(err,errc::invalid_graph,id,"RS source child slots overlap");
        key=joined;
      }source_clades[size_t(id)]=key;
    }
    buffer<uint64_t> ordered_children{*storage_->memory_,true};
    if(!ordered_children.resize(storage_->observations_.children_.size(),err))return false;
    for(size_t i=0;i<ordered_children.size();++i)ordered_children[i]=storage_->observations_.children_[i];
    storage_->memory_->note_copy(ordered_children.size()*sizeof(uint64_t));
    struct clade_order {leaf_set_store* store;buffer<leaf_set_handle>* keys;rs_limits limits;rs_fold_metrics* report;error* problem;}
      source_order{&storage_->clades_,&source_clades,limits,&report,&err};
    const auto compare_clades=[](void* opaque,uint64_t left,uint64_t right,int& order) noexcept {
      auto& input=*static_cast<clade_order*>(opaque);if(!consume(input.limits,*input.report,1,*input.problem))return false;
      order=input.store->compare((*input.keys)[size_t(left)],(*input.keys)[size_t(right)]);return true;
    };
    for(size_t i=0;i<source_nodes;++i){const auto& input=storage_->observations_.nodes_[i];
      if(input.children_count<=1)continue;
      if(normalization==rs_normalization::lexical_left_comb){
        if(!ogi::fallible_sort_u64(ordered_children.data()+size_t(input.children_begin),size_t(input.children_count),compare_clades,&source_order))return false;
      }else{
        if(!consume(limits,report,1,err))return false;
        ++report.input_order_nodes;
        if(!checked_add(report.input_order_children,input.children_count,report.input_order_children))
          return fail(err,errc::overflow,i,"RS input child-order count overflows");
      }
    }
    const auto combine=[&](uint64_t left,uint64_t right,uint64_t& output) noexcept {
      if(!consume(limits,report,1,err))return false;
      const auto left_key=storage_->nodes_[size_t(left)].clade,right_key=storage_->nodes_[size_t(right)].clade;leaf_set_handle key{};bool overlap{};
      if(!storage_->clades_.unite(left_key,right_key,key,overlap,err))return false;
      if(overlap)return fail(err,errc::invalid_graph,left,"RS normalized slots overlap");
      const auto partition_id=storage_->partitions_.size(),slots_begin=storage_->slots_.size(),alternatives_begin=storage_->alternatives_.size();
      if(!storage_->alternatives_.push(left,err)||!storage_->alternatives_.push(right,err)||
         !storage_->slots_.push({left_key,alternatives_begin,1},err)||!storage_->slots_.push({right_key,alternatives_begin+1,1},err)||
         !storage_->partitions_.push({slots_begin,2},err))return false;
      output=storage_->nodes_.size();return storage_->nodes_.push({key,partition_id,1,__UINT64_MAX__},err);
    };
    buffer<uint64_t> child_forms{*storage_->memory_,true};
    struct form_order {rs_fold* owner;rs_limits limits;rs_fold_metrics* report;error* problem;} form_context{this,limits,&report,&err};
    const auto compare_forms=[](void* opaque,uint64_t left,uint64_t right,int& order) noexcept {
      auto& input=*static_cast<form_order*>(opaque);if(!consume(input.limits,*input.report,1,*input.problem))return false;
      order=input.owner->storage_->clades_.compare(input.owner->storage_->nodes_[size_t(left)].clade,input.owner->storage_->nodes_[size_t(right)].clade);return true;
    };
    const auto emit_form=[&](uint64_t source_id) noexcept {
      if(!consume(limits,report,1,err))return false;
      const auto& input=storage_->observations_.nodes_[size_t(source_id)];child_forms.clear();
      if(input.names){
        for(uint64_t i=0;i<input.names;++i){
          if(!consume(limits,report,1,err)||!child_forms.push(observation_to_canonical[size_t(first_leaf[size_t(source_id)]+i)],err))return false;}
        if(normalization==rs_normalization::lexical_left_comb){
          if(!ogi::fallible_sort_u64(child_forms.data(),child_forms.size(),compare_forms,&form_context))return false;
        }else if(input.names>1&&!checked_add(report.input_order_names,input.names,report.input_order_names))
          return fail(err,errc::overflow,source_id,"RS input condensed-name count overflows");
        if(input.names>1)++report.condensed_stars;
      }else{
        for(uint64_t i=0;i<input.children_count;++i){
          const auto child=ordered_children[size_t(input.children_begin+i)],form=source_forms[size_t(child)];
          if(form==__UINT64_MAX__)return fail(err,errc::invalid_graph,child,"RS child form is unavailable");
          if(!consume(limits,report,1,err)||!child_forms.push(form,err))return false;}
        if(child_forms.size()==1)++report.contracted_unaries;
      }
      if(child_forms.empty())return fail(err,errc::invalid_graph,source_id,"RS form has no logical terminal");
      auto result=child_forms[0];
      for(size_t i=1;i<child_forms.size();++i)if(!combine(result,child_forms[i],result))return false;
      if(child_forms.size()>2)report.auxiliary_nodes+=child_forms.size()-2;
      if(!storage_->clades_.exact_equal(storage_->nodes_[size_t(result)].clade,source_clades[size_t(source_id)]))
        return fail(err,errc::invalid_graph,source_id,"RS normalized form changed its logical clade");
      source_forms[size_t(source_id)]=result;return true;
    };
    struct frame {uint64_t node{},next{};};buffer<frame> stack{*storage_->memory_,true};
    if(!stack.push({storage_->observations_.root_,0},err))return false;
    while(!stack.empty()){
      auto& active=stack[stack.size()-1];const auto& input=storage_->observations_.nodes_[size_t(active.node)];
      if(active.next<input.children_count){
        if(!consume(limits,report,1,err))return false;
        const auto child=ordered_children[size_t(input.children_begin+active.next++)];if(!stack.push({child,0},err))return false;
      }else {if(!emit_form(active.node))return false;stack.pop();}
    }
    storage_->root_=source_forms[size_t(storage_->observations_.root_)];
    if(storage_->root_>=storage_->nodes_.size()||storage_->nodes_[size_t(storage_->root_)].clade.count!=leaf_count)
      return fail(err,errc::invalid_graph,storage_->root_,"RS normalized root does not cover the logical leaf universe");
    storage_->ready_=true;return true;
  }();
  report.nodes=storage_->nodes_.size();report.partitions=storage_->partitions_.size();report.slots=storage_->slots_.size();report.alternatives=storage_->alternatives_.size();
  report.logical_leaves=storage_->observations_.leaf_count();report.classes=storage_->observations_.class_count();report.prepared=completed;
  if(completed){const auto& root=storage_->nodes_[size_t(storage_->root_)];report.root_partitions=root.partition_count;
    if(root.partition_count){const auto& part=storage_->partitions_[size_t(root.partitions_begin)];report.root_slots=part.slot_count;
      for(uint64_t i=0;i<part.slot_count;++i)report.root_alternatives+=storage_->slots_[size_t(part.slots_begin+i)].alternative_count;}}
  report.status=completed?rs_status::ready:failure_status(err);storage_->metrics_=report;return completed;
}
bool rs_fold::compatible_with(const rs_fold& other,memory_budget& scratch,rs_limits limits,rs_compat_metrics& report,error& err) const noexcept {
  report={};
  if(!usable()||!other.usable()){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS compatibility needs two ready folds");}
  if(&scratch==storage_->memory_||&scratch==other.storage_->memory_||
     &scratch==storage_->observation_owner_->memory_||&scratch==other.storage_->observation_owner_->memory_){report.status=rs_status::invalid;
    return fail(err,errc::invalid_graph,0,"RS compatibility needs distinct private query scratch");}
  if(storage_.get()==other.storage_.get()||storage_->policy_!=other.storage_->policy_){
    if(!limits.max_work){report.status=rs_status::incomplete;return fail(err,errc::resource_limit,0,"RS compatibility work limit reached");}
    report.work=1;report.completed=true;report.status=rs_status::complete;
    report.compatible=storage_.get()==other.storage_.get();report.reason=report.compatible?rs_compatibility::compatible:rs_compatibility::policy;return true;
  }
  const auto* owner=other.storage_->observation_owner_;
  return compatible_observation_map(owner->observations_,owner->canonical_to_observation_.data(),owner->canonical_to_observation_.size(),
      storage_->force_collisions_||other.storage_->force_collisions_,false,scratch,limits,report,err);
}
bool rs_fold::compatible_observations(const rs_tree& other,memory_budget& scratch,rs_limits limits,
    rs_compat_metrics& report,error& err,bool singletons) const noexcept {
  report={};
  if(!usable()||!other.usable()||&scratch==storage_->memory_||&scratch==storage_->observation_owner_->memory_||&scratch==other.memory_){
    report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS observation comparison needs ready private inputs");}
  uint64_t work{};const auto take=[&](uint64_t n) noexcept {if(n>limits.max_work-work)return fail(err,errc::resource_limit,work,"RS observation name ordering work limit reached");work+=n;return true;};
  buffer<uint64_t> order{scratch,true};
  const bool ordered=[&]() noexcept {
    if(!take(1)||!order.resize(other.leaves_.size(),err))return false;
    for(size_t i=0;i<order.size();++i){if(!take(1))return false;order[i]=i;}
    struct names {const rs_tree& tree;decltype(take)& charge;} context{other,take};
    return ogi::fallible_sort_u64(order.data(),order.size(),[](void* p,uint64_t a,uint64_t b,int& out) noexcept {
      auto& value=*static_cast<names*>(p);const auto x=value.tree.name(a),y=value.tree.name(b);const auto common=x.size<y.size?x.size:y.size;out=0;
      for(size_t i=0;i<common;++i){if(!value.charge(1))return false;if(x.data[i]!=y.data[i]){out=x.data[i]<y.data[i]?-1:1;return true;}}
      out=x.size<y.size?-1:x.size>y.size?1:0;return true;
    },&context);
  }();
  if(!ordered){report.work=work;report.status=failure_status(err);return false;}
  auto remaining=limits;remaining.max_work-=work;
  const bool equal=compatible_observation_map(other,order.data(),order.size(),storage_->force_collisions_,singletons,scratch,remaining,report,err);
  report.work+=work;return equal;
}
bool rs_fold::compatible_observation_map(const rs_tree& other,const uint64_t* mapping,size_t count,
    bool collisions,bool singletons,memory_budget& scratch,rs_limits limits,rs_compat_metrics& report,error& err) const noexcept {
  report={};
  if(!usable()||!other.usable()||(count&&!mapping)){report.status=rs_status::invalid;
    return fail(err,errc::invalid_graph,0,"RS compatibility needs ready observations and complete logical mapping");}
  if(&scratch==storage_->memory_||&scratch==storage_->observation_owner_->memory_||&scratch==other.memory_){
    report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS compatibility needs distinct private query scratch");}
  const auto take=[&](uint64_t count) noexcept {
    if(count>limits.max_work-report.work)return fail(err,errc::resource_limit,report.work,"RS compatibility work limit reached");
    report.work+=count;return true;
  };
  const auto different=[&](rs_compatibility reason) noexcept {report.reason=reason;report.compatible=false;return true;};
  const bool completed=[&]() noexcept {
    if(!take(1))return false;
    const auto* left_owner=storage_->observation_owner_;
    const auto& left=left_owner->observations_;const auto& right=other;
    const auto left_reference=left.reference_identity(),right_reference=right.reference_identity();
    if(left_reference.size!=right_reference.size)return different(rs_compatibility::reference_identity);
    for(size_t i=0;i<left_reference.size;++i){
      if(!take(1))return false;
      ++report.reference_identity_bytes;
      if(left_reference.data[i]!=right_reference.data[i])return different(rs_compatibility::reference_identity);
    }
    if(left.reference_.size()!=right.reference_.size())return different(rs_compatibility::reference_states);
    for(size_t i=0;i<left.reference_.size();++i){
      if(!take(1))return false;
      ++report.reference_sites;
      if(left.reference_[i]!=right.reference_[i])return different(rs_compatibility::reference_states);
    }
    if(left_owner->canonical_to_observation_.size()!=count)return different(rs_compatibility::leaf_names);
    if(singletons){
      for(const auto& entry:left.entries_){if(!take(1))return false;
        if(!entry.mask||(entry.mask&(entry.mask-1)))return different(rs_compatibility::masks);}
      for(const auto& entry:right.entries_){if(!take(1))return false;
        if(!entry.mask||(entry.mask&(entry.mask-1)))return different(rs_compatibility::masks);}
    }
    struct payload_pair {uint64_t left{__UINT64_MAX__},right{__UINT64_MAX__};};
    buffer<payload_pair> cache{scratch,true};size_t pairs{};
    const auto pair_hash=[&](uint64_t a,uint64_t b) noexcept -> uint64_t {
      if(collisions)return uint64_t{1};
      auto value=a+0x9e3779b97f4a7c15ULL;value=(value^(value>>30))*0xbf58476d1ce4e5b9ULL;
      value^=b+0x94d049bb133111ebULL+(value<<6)+(value>>2);return value^(value>>27);
    };
    const auto grow=[&]() noexcept {
      if(cache.size()>__SIZE_MAX__/2)return fail(err,errc::overflow,0,"RS compatibility cache capacity overflows");
      const auto capacity=cache.empty()?size_t{16}:cache.size()*2;buffer<payload_pair> next{scratch,true};
      if(!next.resize(capacity,err))return false;
      for(const auto& pair:cache){
        if(!take(1))return false;
        if(pair.left==__UINT64_MAX__)continue;
        auto slot=size_t(pair_hash(pair.left,pair.right))&(capacity-1);
        while(next[slot].left!=__UINT64_MAX__){if(!take(1))return false;
        ++report.cache_probes;slot=(slot+1)&(capacity-1);}
        if(!take(1))return false;
        ++report.cache_probes;next[slot]=pair;
      }
      cache=static_cast<buffer<payload_pair>&&>(next);return true;
    };
    for(size_t rank=0;rank<left_owner->canonical_to_observation_.size();++rank){
      if(!take(1))return false;
      ++report.names_checked;
      const auto a=name(rank),b=right.name(mapping[rank]);
      if(a.size!=b.size)return different(rs_compatibility::leaf_names);
      for(size_t i=0;i<a.size;++i){if(!take(1))return false;if(a.data[i]!=b.data[i])return different(rs_compatibility::leaf_names);}
      const auto lp=left.leaves_[size_t(left_owner->canonical_to_observation_[rank])].payload;
      const auto rp=right.leaves_[size_t(mapping[rank])].payload;
      if(cache.empty()||pairs>=cache.size()/2)if(!grow())return false;
      auto slot=size_t(pair_hash(lp,rp))&(cache.size()-1);bool hit{};
      while(cache[slot].left!=__UINT64_MAX__){
        if(!take(1))return false;
        ++report.cache_probes;
        if(cache[slot].left==lp&&cache[slot].right==rp){hit=true;break;}
        slot=(slot+1)&(cache.size()-1);
      }
      if(hit){++report.cache_hits;continue;}
      if(!take(1))return false;
      ++report.cache_probes;++report.payload_pairs;
      const auto& lrow=left.payloads_[size_t(lp)];const auto& rrow=right.payloads_[size_t(rp)];
      if(lrow.count!=rrow.count)return different(rs_compatibility::masks);
      for(uint64_t i=0;i<lrow.count;++i){
        if(!take(1))return false;
        ++report.entries_checked;
        const auto& lentry=left.entries_[size_t(lrow.begin+i)];const auto& rentry=right.entries_[size_t(rrow.begin+i)];
        if(lentry.site!=rentry.site||lentry.mask!=rentry.mask)return different(rs_compatibility::masks);
      }
      // Ordered IDs belong to these exact two immutable backings. Insert only
      // after full equality; no cache or source pointer survives this call.
      cache[slot]={lp,rp};++pairs;
    }
    report.compatible=true;report.reason=rs_compatibility::compatible;return true;
  }();
  report.completed=completed;report.status=completed?rs_status::complete:failure_status(err);
  if(!completed){report.compatible=false;report.reason=rs_compatibility::unknown;}
  return completed;
}
bool rs_fold::score(rs_limits limits,rs_score_metrics& report,error& err,memory_budget* scratch) const noexcept {
  report={};report.resolution=storage_&&storage_->metrics_.normalization!=rs_normalization::lexical_left_comb?
    rs_resolution::fixed_binary:rs_resolution::canonical_left_comb;
  if(!usable()){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS fold is not ready");}
  report.prepared=true;
  if(storage_->union_root_){report.status=rs_status::unsupported;
    return fail(err,errc::unsupported,0,"RS fixed-fold scorer does not optimize union grammar choices");}
  const auto& observed=observations();
  report.nodes=storage_->nodes_.size();report.edges=storage_->alternatives_.size();report.logical_leaves=observed.leaf_count();
  report.physical_leaves=observed.physical_leaf_count();report.payloads=observed.payload_count();
  report.sites=observed.site_count();report.classes=observed.class_count();report.observation_entries=storage_->metrics_.observations.observation_entries;
  const auto take=[&](uint64_t count) noexcept {
    if(count>limits.max_work-report.work)return fail(err,errc::resource_limit,report.work,"RS fold score work limit reached");
    report.work+=count;return true;
  };
  struct message {uint64_t baseline{};uint8_t states{};};
  const bool completed=[&]() noexcept {
    buffer<message> messages{scratch?*scratch:*storage_->memory_,true};if(!messages.resize(storage_->nodes_.size(),err))return false;
    for(uint64_t cls=0;cls<observed.class_count();++cls){const auto& site_class=*observed.class_info(cls);
      for(size_t id=0;id<storage_->nodes_.size();++id){const auto& form=storage_->nodes_[id];auto& output=messages[id];
        if(form.logical_leaf!=__UINT64_MAX__){
          if(!take(1))return false;
          uint8_t allowed{};
          if(!mask(form.logical_leaf,site_class.representative_site,allowed,err))return false;
          output={0,allowed};continue;
        }
        if(form.partition_count!=1)return fail(err,errc::unsupported,id,"RS fixed-fold score does not optimize alternative partitions");
        const auto& partition=storage_->partitions_[size_t(form.partitions_begin)];uint64_t inside[4]{};
        for(unsigned state=0;state<4;++state)for(uint64_t s=0;s<partition.slot_count;++s){
          if(!take(1))return false;
          const auto& slot=storage_->slots_[size_t(partition.slots_begin+s)];
          if(slot.alternative_count!=1)return fail(err,errc::unsupported,id,"RS fixed-fold score does not optimize slot alternatives");
          const auto child=storage_->alternatives_[size_t(slot.alternatives_begin)];
          if(child>=id)return fail(err,errc::invalid_graph,id,"RS fold is not in child-before-parent order");
          const auto& part=messages[size_t(child)];uint64_t cost{};
          if(!checked_add(part.baseline,uint64_t(!(part.states&(1u<<state))),cost)||!checked_add(inside[state],cost,inside[state]))return fail(err,errc::overflow,id,"RS normalized inside cost overflows");
        }
        auto minimum=inside[0];for(unsigned state=1;state<4;++state)if(inside[state]<minimum)minimum=inside[state];
        uint8_t states{};for(unsigned state=0;state<4;++state)if(inside[state]==minimum)states|=uint8_t(1u<<state);output={minimum,states};
      }
      if(!take(1))return false;
      const auto& root=messages[size_t(storage_->root_)];
      const uint64_t ua=!(root.states&(1u<<site_class.reference));uint64_t score{},weighted{},weighted_ua{};
      if(!checked_add(root.baseline,ua,score)||!checked_mul(score,site_class.weight,weighted)||!checked_mul(ua,site_class.weight,weighted_ua)||
         !checked_add(report.score,weighted,report.score)||!checked_add(report.ua_score,weighted_ua,report.ua_score))return fail(err,errc::overflow,site_class.representative_site,"RS normalized weighted score overflows");
    }return true;
  }();
  if(!completed){report.score=0;report.ua_score=0;}
  report.completed=completed;report.status=completed?rs_status::complete:failure_status(err);return completed;
}
} // namespace ogi_phylo
