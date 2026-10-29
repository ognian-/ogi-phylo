#include <ogi_phylo/rs_fold.hpp>

namespace ogi_phylo {
namespace {
bool consume(rs_limits limits,rs_fold_metrics& report,uint64_t count,error& err) noexcept {
  if(count>limits.max_work-report.work)return fail(err,errc::resource_limit,report.work,"RS fold work limit reached");
  report.work+=count;return true;
}
rs_status failure_status(const error& err) noexcept {
  return err.code==errc::resource_limit?rs_status::incomplete:err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
}
using compare_ids=bool(*)(void*,uint64_t,uint64_t,int&,error&) noexcept;
// Two bounded native consumers use this ordinary compiled heapsort. Records
// remain fixed; only caller-owned integer IDs move.
bool sort_ids(uint64_t* values,size_t count,compare_ids compare,void* context,error& err) noexcept {
  const auto sift=[&](size_t start,size_t end) noexcept {
    auto root=start;while(root<end/2){size_t child=root*2+1;int order{};
      if(child+1<end){if(!compare(context,values[child],values[child+1],order,err))return false;if(order<0)++child;}
      if(!compare(context,values[root],values[child],order,err))return false;
      if(order>=0)break;
      const auto tmp=values[root];values[root]=values[child];values[child]=tmp;root=child;
    }return true;
  };
  for(size_t i=count/2;i-- >0;)if(!sift(i,count))return false;
  for(size_t end=count;end>1;--end){const auto tmp=values[0];values[0]=values[end-1];values[end-1]=tmp;if(!sift(0,end-1))return false;}
  return true;
}
}
const rs_fold_node* rs_fold::node(uint64_t id) const noexcept{return ready_&&id<nodes_.size()?&nodes_[size_t(id)]:nullptr;}
const rs_fold_partition* rs_fold::partition(uint64_t id) const noexcept{return ready_&&id<partitions_.size()?&partitions_[size_t(id)]:nullptr;}
const rs_fold_slot* rs_fold::slot(uint64_t id) const noexcept{return ready_&&id<slots_.size()?&slots_[size_t(id)]:nullptr;}
uint64_t rs_fold::alternative(uint64_t id) const noexcept{return ready_&&id<alternatives_.size()?alternatives_[size_t(id)]:__UINT64_MAX__;}
byte_view rs_fold::name(uint64_t rank) const noexcept {
  return ready_&&rank<canonical_to_observation_.size()?observations_.name(canonical_to_observation_[size_t(rank)]):byte_view{};
}
bool rs_fold::mask(uint64_t rank,uint64_t site,uint8_t& out,error& err) const noexcept {
  if(!ready_||rank>=canonical_to_observation_.size())return fail(err,errc::invalid_graph,rank,"RS fold logical leaf index is invalid");
  return observations_.mask(canonical_to_observation_[size_t(rank)],site,out,err);
}
leaf_set_cursor rs_fold::begin_clade(uint64_t form) const noexcept {
  return ready_&&form<nodes_.size()?clades_.begin(nodes_[size_t(form)].clade):leaf_set_cursor{};
}
bool rs_fold::next_clade(leaf_set_cursor& cursor,uint64_t& rank) const noexcept{return ready_&&clades_.next(cursor,rank);}

bool rs_fold::initialize(const graph& source,const load_options& options,rs_limits limits,rs_fold_metrics& report,error& err) noexcept {
  report={};if(attempted_){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS fold initialized twice");}
  attempted_=true;
  const bool completed=[&]() noexcept {
    if(!observations_.initialize(source,options,limits,report.observations,err)){report.work=report.observations.work;return false;}
    report.work=report.observations.work;memory_=options.memory;
    nodes_=buffer<rs_fold_node>{*memory_};partitions_=buffer<rs_fold_partition>{*memory_};
    slots_=buffer<rs_fold_slot>{*memory_};alternatives_=buffer<uint64_t>{*memory_};
    canonical_to_observation_=buffer<uint64_t>{*memory_};
    if(!pool_.initialize(*memory_,options.storage,err)||!clades_.initialize(*memory_,pool_,err,options.force_hash_collisions))return false;
    const auto leaf_count=observations_.leaves_.size();
    if(!canonical_to_observation_.resize(leaf_count,err)||!nodes_.reserve(leaf_count,err))return false;
    for(size_t i=0;i<leaf_count;++i)canonical_to_observation_[i]=i;
    struct name_order {rs_fold* owner;rs_limits limits;rs_fold_metrics* report;} names{this,limits,&report};
    const auto compare_names=[](void* opaque,uint64_t left,uint64_t right,int& order,error& problem) noexcept {
      auto& input=*static_cast<name_order*>(opaque);const auto a=input.owner->observations_.name(left),b=input.owner->observations_.name(right);
      const auto common=a.size<b.size?a.size:b.size;order=0;
      for(size_t i=0;i<common;++i){if(!consume(input.limits,*input.report,1,problem))return false;
        if(a.data[i]!=b.data[i]){order=a.data[i]<b.data[i]?-1:1;return true;}}
      order=a.size<b.size?-1:a.size>b.size?1:0;return true;
    };
    if(!sort_ids(canonical_to_observation_.data(),leaf_count,compare_names,&names,err))return false;
    buffer<uint64_t> observation_to_canonical{*memory_,true},first_leaf{*memory_,true},source_forms{*memory_,true};
    buffer<leaf_set_handle> source_clades{*memory_,true};
    const auto source_nodes=observations_.nodes_.size();
    if(!observation_to_canonical.resize(leaf_count,err)||!first_leaf.resize(source_nodes,err)||
       !source_forms.resize(source_nodes,err)||!source_clades.resize(source_nodes,err))return false;
    for(size_t i=0;i<source_nodes;++i){first_leaf[i]=__UINT64_MAX__;source_forms[i]=__UINT64_MAX__;}
    for(size_t rank=0;rank<leaf_count;++rank){
      if(!consume(limits,report,1,err))return false;
      const auto observation=canonical_to_observation_[rank];observation_to_canonical[size_t(observation)]=rank;
      leaf_set_handle key{};if(!clades_.singleton(rank,key,err)||!nodes_.push({key,0,0,rank},err))return false;
    }
    for(size_t i=0;i<leaf_count;++i){const auto id=observations_.leaves_[i].node;
      if(first_leaf[size_t(id)]==__UINT64_MAX__)first_leaf[size_t(id)]=i;}
    for(const auto physical:observations_.physical_){
      leaf_set_handle key{};const auto& input=observations_.nodes_[size_t(physical)];
      for(uint64_t i=0;i<input.names;++i){
        if(!consume(limits,report,1,err))return false;
        const auto rank=observation_to_canonical[size_t(first_leaf[size_t(physical)]+i)];leaf_set_handle joined{};bool overlap{};
        if(!clades_.unite(key,nodes_[size_t(rank)].clade,joined,overlap,err))return false;
        if(overlap)return fail(err,errc::invalid_graph,physical,"RS condensed logical clade overlaps");
        key=joined;
      }source_clades[size_t(physical)]=key;
    }
    for(size_t ordinal=observations_.topological_.size();ordinal-- >0;){
      const auto id=observations_.topological_[ordinal];if(id==observations_.ua_)continue;
      const auto& input=observations_.nodes_[size_t(id)];if(input.names)continue;
      leaf_set_handle key{};for(uint64_t i=0;i<input.children_count;++i){
        if(!consume(limits,report,1,err))return false;
        const auto child=observations_.children_[size_t(input.children_begin+i)];leaf_set_handle joined{};bool overlap{};
        if(!clades_.unite(key,source_clades[size_t(child)],joined,overlap,err))return false;
        if(overlap)return fail(err,errc::invalid_graph,id,"RS source child slots overlap");
        key=joined;
      }source_clades[size_t(id)]=key;
    }
    buffer<uint64_t> ordered_children{*memory_,true};
    if(!ordered_children.resize(observations_.children_.size(),err))return false;
    for(size_t i=0;i<ordered_children.size();++i)ordered_children[i]=observations_.children_[i];
    memory_->note_copy(ordered_children.size()*sizeof(uint64_t));
    struct clade_order {leaf_set_store* store;buffer<leaf_set_handle>* keys;rs_limits limits;rs_fold_metrics* report;}
      source_order{&clades_,&source_clades,limits,&report};
    const auto compare_clades=[](void* opaque,uint64_t left,uint64_t right,int& order,error& problem) noexcept {
      auto& input=*static_cast<clade_order*>(opaque);if(!consume(input.limits,*input.report,1,problem))return false;
      order=input.store->compare((*input.keys)[size_t(left)],(*input.keys)[size_t(right)]);return true;
    };
    for(size_t i=0;i<source_nodes;++i){const auto& input=observations_.nodes_[i];
      if(input.children_count>1&&!sort_ids(ordered_children.data()+size_t(input.children_begin),size_t(input.children_count),compare_clades,&source_order,err))return false;}
    const auto combine=[&](uint64_t left,uint64_t right,uint64_t& output) noexcept {
      if(!consume(limits,report,1,err))return false;
      const auto left_key=nodes_[size_t(left)].clade,right_key=nodes_[size_t(right)].clade;leaf_set_handle key{};bool overlap{};
      if(!clades_.unite(left_key,right_key,key,overlap,err))return false;
      if(overlap)return fail(err,errc::invalid_graph,left,"RS normalized slots overlap");
      const auto partition_id=partitions_.size(),slots_begin=slots_.size(),alternatives_begin=alternatives_.size();
      if(!alternatives_.push(left,err)||!alternatives_.push(right,err)||
         !slots_.push({left_key,alternatives_begin,1},err)||!slots_.push({right_key,alternatives_begin+1,1},err)||
         !partitions_.push({slots_begin,2},err))return false;
      output=nodes_.size();return nodes_.push({key,partition_id,1,__UINT64_MAX__},err);
    };
    buffer<uint64_t> child_forms{*memory_,true};
    struct form_order {rs_fold* owner;rs_limits limits;rs_fold_metrics* report;} form_context{this,limits,&report};
    const auto compare_forms=[](void* opaque,uint64_t left,uint64_t right,int& order,error& problem) noexcept {
      auto& input=*static_cast<form_order*>(opaque);if(!consume(input.limits,*input.report,1,problem))return false;
      order=input.owner->clades_.compare(input.owner->nodes_[size_t(left)].clade,input.owner->nodes_[size_t(right)].clade);return true;
    };
    const auto emit_form=[&](uint64_t source_id) noexcept {
      if(!consume(limits,report,1,err))return false;
      const auto& input=observations_.nodes_[size_t(source_id)];child_forms.clear();
      if(input.names){
        for(uint64_t i=0;i<input.names;++i){
          if(!consume(limits,report,1,err)||!child_forms.push(observation_to_canonical[size_t(first_leaf[size_t(source_id)]+i)],err))return false;}
        if(!sort_ids(child_forms.data(),child_forms.size(),compare_forms,&form_context,err))return false;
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
      if(!clades_.exact_equal(nodes_[size_t(result)].clade,source_clades[size_t(source_id)]))
        return fail(err,errc::invalid_graph,source_id,"RS normalized form changed its logical clade");
      source_forms[size_t(source_id)]=result;return true;
    };
    struct frame {uint64_t node{},next{};};buffer<frame> stack{*memory_,true};
    if(!stack.push({observations_.root_,0},err))return false;
    while(!stack.empty()){
      auto& active=stack[stack.size()-1];const auto& input=observations_.nodes_[size_t(active.node)];
      if(active.next<input.children_count){
        if(!consume(limits,report,1,err))return false;
        const auto child=ordered_children[size_t(input.children_begin+active.next++)];if(!stack.push({child,0},err))return false;
      }else {if(!emit_form(active.node))return false;stack.pop();}
    }
    root_=source_forms[size_t(observations_.root_)];
    if(root_>=nodes_.size()||nodes_[size_t(root_)].clade.count!=leaf_count)
      return fail(err,errc::invalid_graph,root_,"RS normalized root does not cover the logical leaf universe");
    ready_=true;return true;
  }();
  report.nodes=nodes_.size();report.partitions=partitions_.size();report.slots=slots_.size();report.alternatives=alternatives_.size();
  report.logical_leaves=observations_.leaf_count();report.classes=observations_.class_count();report.prepared=completed;
  report.status=completed?rs_status::ready:failure_status(err);metrics_=report;return completed;
}
bool rs_fold::score(rs_limits limits,rs_score_metrics& report,error& err,memory_budget* scratch) const noexcept {
  report={};report.resolution=rs_resolution::canonical_left_comb;report.prepared=ready_;
  report.nodes=nodes_.size();report.edges=alternatives_.size();report.logical_leaves=observations_.leaf_count();
  report.physical_leaves=observations_.physical_leaf_count();report.payloads=observations_.payload_count();
  report.sites=observations_.site_count();report.classes=observations_.class_count();report.observation_entries=metrics_.observations.observation_entries;
  if(!ready_){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS fold is not ready");}
  const auto take=[&](uint64_t count) noexcept {
    if(count>limits.max_work-report.work)return fail(err,errc::resource_limit,report.work,"RS fold score work limit reached");
    report.work+=count;return true;
  };
  struct message {uint64_t baseline{};uint8_t states{};};
  const bool completed=[&]() noexcept {
    buffer<message> messages{scratch?*scratch:*memory_,true};if(!messages.resize(nodes_.size(),err))return false;
    for(uint64_t cls=0;cls<observations_.class_count();++cls){const auto& site_class=*observations_.class_info(cls);
      for(size_t id=0;id<nodes_.size();++id){const auto& form=nodes_[id];auto& output=messages[id];
        if(form.logical_leaf!=__UINT64_MAX__){
          if(!take(1))return false;
          uint8_t observed{};
          if(!observations_.mask(canonical_to_observation_[size_t(form.logical_leaf)],site_class.representative_site,observed,err))return false;
          output={0,observed};continue;
        }
        if(form.partition_count!=1)return fail(err,errc::unsupported,id,"RS fixed-fold score does not optimize alternative partitions");
        const auto& partition=partitions_[size_t(form.partitions_begin)];uint64_t inside[4]{};
        for(unsigned state=0;state<4;++state)for(uint64_t s=0;s<partition.slot_count;++s){
          if(!take(1))return false;
          const auto& slot=slots_[size_t(partition.slots_begin+s)];
          if(slot.alternative_count!=1)return fail(err,errc::unsupported,id,"RS fixed-fold score does not optimize slot alternatives");
          const auto child=alternatives_[size_t(slot.alternatives_begin)];
          if(child>=id)return fail(err,errc::invalid_graph,id,"RS fold is not in child-before-parent order");
          const auto& part=messages[size_t(child)];uint64_t cost{};
          if(!checked_add(part.baseline,uint64_t(!(part.states&(1u<<state))),cost)||!checked_add(inside[state],cost,inside[state]))return fail(err,errc::overflow,id,"RS normalized inside cost overflows");
        }
        auto minimum=inside[0];for(unsigned state=1;state<4;++state)if(inside[state]<minimum)minimum=inside[state];
        uint8_t states{};for(unsigned state=0;state<4;++state)if(inside[state]==minimum)states|=uint8_t(1u<<state);output={minimum,states};
      }
      if(!take(1))return false;
      const auto& root=messages[size_t(root_)];
      const uint64_t ua=!(root.states&(1u<<site_class.reference));uint64_t score{},weighted{},weighted_ua{};
      if(!checked_add(root.baseline,ua,score)||!checked_mul(score,site_class.weight,weighted)||!checked_mul(ua,site_class.weight,weighted_ua)||
         !checked_add(report.score,weighted,report.score)||!checked_add(report.ua_score,weighted_ua,report.ua_score))return fail(err,errc::overflow,site_class.representative_site,"RS normalized weighted score overflows");
    }return true;
  }();
  if(!completed){report.score=0;report.ua_score=0;}
  report.completed=completed;report.status=completed?rs_status::complete:failure_status(err);return completed;
}
} // namespace ogi_phylo
