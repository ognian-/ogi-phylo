#include <ogi_phylo/rs_part_family.hpp>
#include "rs_fold_internal.hpp"
#include "rs_context_internal.hpp"
#include "rs_envelope_internal.hpp"
#include "rs_materialize_internal.hpp"
#include "rs_scaffold_internal.hpp"
#include <ogi/intrusive_ref_count.hpp>
#include <ogi/owned_object_array.hpp>

namespace ogi_phylo {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
using rs_context_detail::meter;
struct part_option {uint64_t source{},node{};};
struct part_partition {
  buffer<part_option> options[2];
  rs_part_partition_metrics metrics{};
  explicit part_partition(memory_budget& owner) noexcept
    :options{buffer<part_option>{owner},buffer<part_option>{owner}}{}
};
rs_status part_failure(const error& err) noexcept {
  return err.code==errc::resource_limit?rs_status::incomplete:err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
}
bool add(uint64_t& out,uint64_t value,error& err) noexcept {
  uint64_t next{};
  if(!checked_add(out,value,next))return fail(err,errc::overflow,0,"RS part-family counter overflows");
  out=next;return true;
}
bool children(const rs_fold& source,uint64_t id,uint64_t (&out)[2],meter& work) noexcept {
  if(!work.take())return false;
  const auto* node=source.node(id);
  if(!node||node->logical_leaf!=none||node->partition_count!=1)
    return fail(work.err,errc::unsupported,id,"RS part needs one fixed binary internal form");
  const auto* partition=source.partition(node->partitions_begin);
  if(!partition||partition->slot_count!=2)return fail(work.err,errc::unsupported,id,"RS part needs two ordered child slots");
  for(unsigned s=0;s<2;++s){
    if(!work.take())return false;
    const auto* slot=source.slot(partition->slots_begin+s);
    if(!slot||slot->alternative_count!=1)return fail(work.err,errc::unsupported,id,"RS part source has child choices");
    out[s]=source.alternative(slot->alternatives_begin);
    if(out[s]>=id||!source.node(out[s]))return fail(work.err,errc::invalid_graph,id,"RS part child order is invalid");
  }
  return true;
}
bool select_named_part(const rs_fold& carrier,uint64_t leaves,byte_view descendant,
    uint64_t& cut,meter& work) noexcept {
  if(!leaves||!descendant.size||!descendant.data)
    return fail(work.err,errc::unsupported,0,"RS part pair needs a positive named second clade");
  uint64_t named=none;
  for(uint64_t rank=0;rank<carrier.observations().leaf_count();++rank){
    if(!work.take())return false;
    const auto name=carrier.name(rank);if(name.size!=descendant.size)continue;
    bool equal=true;
    for(size_t i=0;i<name.size;++i){if(!work.take())return false;if(name.data[i]!=descendant.data[i]){equal=false;break;}}
    if(equal){named=rank;break;}
  }
  if(named==none)return fail(work.err,errc::unsupported,0,"RS part descendant name is absent from the carrier");
  for(uint64_t id=0;id<carrier.node_count();++id){
    if(!work.take())return false;
    const auto* node=carrier.node(id);
    if(id==carrier.root()||node->logical_leaf!=none||node->clade.count!=leaves)continue;
    bool contains{};auto members=carrier.begin_clade(id);uint64_t rank{};
    while(carrier.next_clade(members,rank)){
      if(!work.take())return false;
      if(rank==named){contains=true;break;}
      if(rank>named)break;
    }
    if(!contains)continue;
    if(cut!=none)return fail(work.err,errc::unsupported,leaves,"RS part named selector is ambiguous");
    cut=id;
  }
  if(cut==none)return fail(work.err,errc::unsupported,leaves,"RS part named selector has no proper internal clade");
  return true;
}
bool response(const rs_context_detail::message& m,unsigned a,uint64_t& out,error& err) noexcept {
  if(!m.states||m.states>15||m.minimum==none)return fail(err,errc::invalid_graph,0,"RS part attached message is invalid");
  return rs_context_detail::sum_cost(m.minimum,uint64_t(!(m.states&(1u<<a))),out,err);
}
bool same_clade(const rs_fold& a,uint64_t na,const rs_fold& b,uint64_t nb,bool& equal,meter& work) noexcept {
  equal=false;
  if(!work.take())return false;
  const auto* x=a.node(na);const auto* y=b.node(nb);
  if(!x||!y)return fail(work.err,errc::invalid_graph,0,"RS part clade source is invalid");
  if(x->clade.count!=y->clade.count)return true;
  auto ac=a.begin_clade(na),bc=b.begin_clade(nb);uint64_t seen{};
  for(;;){
    if(!work.take())return false;
    uint64_t av{},bv{};const auto ar=a.next_clade(ac,av),br=b.next_clade(bc,bv);
    if(ar!=br)return true;
    if(!ar){
      if(seen!=x->clade.count)return fail(work.err,errc::invalid_graph,na,"RS part clade member count is invalid");
      equal=true;return true;
    }
    if(av!=bv)return true;
    ++seen;
  }
}
bool same_shape(const rs_fold& a,uint64_t na,const rs_fold& b,uint64_t nb,
    memory_budget& query,bool& equal,meter& work) noexcept {
  struct pair {uint64_t a{},b{};};buffer<pair> pending{query,true};equal=false;
  if(!pending.push({na,nb},work.err))return false;
  while(!pending.empty()){
    if(!work.take())return false;
    const auto p=pending[pending.size()-1];pending.pop();
    const auto* x=a.node(p.a);const auto* y=b.node(p.b);
    if(!x||!y)return fail(work.err,errc::invalid_graph,0,"RS part shape source is invalid");
    if(x->logical_leaf!=none||y->logical_leaf!=none){if(x->logical_leaf!=y->logical_leaf)return true;continue;}
    uint64_t xc[2]{},yc[2]{};if(!children(a,p.a,xc,work)||!children(b,p.b,yc,work))return false;
    for(unsigned s=0;s<2;++s)if(!pending.push({xc[s],yc[s]},work.err))return false;
  }
  equal=true;return work.take(0);
}
struct source_selection {uint64_t partition{none},child[2]{};bool fresh[2]{};};
}
struct rs_part_family::state {
  uint64_t references{1};memory_budget* memory{};error pin_allocation_problem{};rs_context context{};
  ogi::owned_object_array<rs_fold> pin_roots;
  // Borrowed views into the fixed bank; only successfully shared roots enter.
  buffer<rs_fold*> pins;part_partition first;buffer<part_partition*> other;
  uint64_t partition_count{1};
  rs_part_family_metrics metrics{};bool ready{},partitioned{};
  explicit state(memory_budget& owner) noexcept
    :memory{&owner},pins{owner},first{owner},other{owner}{}
  state(const state&)=delete;state& operator=(const state&)=delete;
  state(state&&)=delete;state& operator=(state&&)=delete;
  ~state(){
    first.options[0].clear();first.options[1].clear();
    for(auto* part:other)if(part){part->~part_partition();memory->deallocate(part);}
    pins.clear();pin_roots.reset();
  }
  bool prepare_pins(size_t capacity,error& err) noexcept {
    if(pin_roots.capacity())return pin_roots.capacity()==capacity?true:
      fail(err,errc::invalid_graph,capacity,"RS part pin bank capacity differs");
    pin_allocation_problem={};
    const ogi::byte_callback_allocator provider{this,
      [](void* context,size_t bytes) noexcept -> void* {
        auto& value=*static_cast<state*>(context);
        return value.memory->allocate(bytes,value.pin_allocation_problem);
      },[](void* context,void* allocation) noexcept {
        static_cast<state*>(context)->memory->deallocate(allocation);
      }};
    const auto allocated=pin_roots.try_allocate(capacity,provider);
    if(allocated)return true;
    if(pin_allocation_problem.code!=errc::none){err=pin_allocation_problem;return false;}
    return fail(err,allocated.error()==ogi::resource_errc::arithmetic_overflow?errc::overflow:errc::resource_limit,
      capacity,"RS part pin storage cannot be prepared");
  }
  bool pin_source(const rs_fold& source,error& err) noexcept {
    const auto root=pin_roots.try_emplace_back();
    if(!root)return fail(err,errc::invalid_graph,pin_roots.size(),"RS part pin prefix exceeds prepared storage");
    auto* pin=*root;
    // A failed share or view publication stays privately owned until teardown.
    return pin->share_from(source,err)&&pins.push(pin,err);
  }
  part_partition* partition(uint64_t id) noexcept {
    return id>=partition_count?nullptr:id?other[id-1]:&first;
  }
  const part_partition* partition(uint64_t id) const noexcept {
    return id>=partition_count?nullptr:id?other[id-1]:&first;
  }
  const rs_fold* source(uint64_t index,error& err) const noexcept {
    if(!index){
      if(context.usable())return context.carrier_view(err);
      // Only private topology-only construction pins its carrier first while
      // leaving context unusable. No public ready/scoring family can escape.
      if(!pins.empty())return pins[0];
      fail(err,errc::invalid_graph,0,"RS part carrier pin is unavailable");return nullptr;
    }
    if(index>pins.size()){fail(err,errc::invalid_graph,index,"RS part source pin is unavailable");return nullptr;}
    return pins[size_t(index-1)];
  }
  bool classify(const rs_fold& carrier,uint64_t cut,const rs_fold& incoming,uint64_t source_index,memory_budget& query,
      source_selection& selected,meter& work) const noexcept {
    selected={};uint64_t source_cut=none;
    for(uint64_t id=0;id<incoming.node_count();++id){
      if(!work.take())return false;
      if(incoming.node(id)->clade.count!=carrier.node(cut)->clade.count)continue;
      bool equal{};if(!same_clade(carrier,cut,incoming,id,equal,work))return false;
      if(!equal)continue;
      if(source_cut!=none)return fail(work.err,errc::invalid_graph,id,"RS part donor clade is ambiguous");
      source_cut=id;
    }
    if(source_cut==none)return fail(work.err,errc::unsupported,source_index,"RS part donor lacks the exact anchor clade");
    if(!children(incoming,source_cut,selected.child,work))return false;
    for(uint64_t p=0;p<partition_count;++p){
      const auto* part=partition(p);bool matching=true;
      for(unsigned s=0;s<2;++s){
        const auto option=part->options[s][0];const auto* pinned=source(option.source,work.err);if(!pinned)return false;
        bool equal{};if(!same_clade(*pinned,option.node,incoming,selected.child[s],equal,work))return false;
        if(!equal){
          if(!partitioned)return fail(work.err,errc::unsupported,s,"RS part donor ordered child clades differ");
          matching=false;break;
        }
      }
      if(matching){selected.partition=p;break;}
    }
    {
      rs_context_detail::fixed_tree tree{query};
      if(!rs_context_detail::prepare_tree(incoming,source_cut,source_cut,tree,work))return false;
      for(const auto& node:tree.nodes){
        if(!work.take())return false;
        if(node.logical_leaf==none&&node.child_count!=2)
          return fail(work.err,errc::unsupported,node.source,"RS part donor descendants must be fixed binary forms");
      }
    }
    const auto* part=selected.partition==none?nullptr:partition(selected.partition);
    for(unsigned s=0;s<2;++s){
      bool duplicate{};
      if(part)for(const auto& option:part->options[s]){
        const auto* pinned=source(option.source,work.err);if(!pinned)return false;
        bool equal{};if(!same_shape(*pinned,option.node,incoming,selected.child[s],query,equal,work))return false;
        if(equal){duplicate=true;break;}
      }
      selected.fresh[s]=!duplicate;
    }
    return work.take(0);
  }
  bool add_source(const rs_fold& incoming,uint64_t source_index,const source_selection& selected,size_t pin_capacity,const rs_part_family_limits& limits,
      rs_part_family_metrics& report,meter& work) noexcept {
    auto* part=selected.partition==none?nullptr:partition(selected.partition);
    const uint64_t left=part?part->options[0].size():0,right=part?part->options[1].size():0;
    for(unsigned s=0;s<2;++s)
      if(selected.fresh[s]&&part&&part->options[s].size()>=limits.max_options)
        return fail(work.err,errc::resource_limit,s,"RS part option limit reached");
    uint64_t product{},old_product{},derivations{};
    if(!checked_mul(left,right,old_product)||
       !checked_mul(left+uint64_t(selected.fresh[0]),right+uint64_t(selected.fresh[1]),product)||
       report.derivations<old_product||!checked_add(report.derivations-old_product,product,derivations))
      return fail(work.err,errc::overflow,source_index,"RS part derivation count overflows");
    if(derivations>limits.max_derivations)return fail(work.err,errc::resource_limit,derivations,"RS part derivation limit reached");
    const auto copy=[&](uint64_t bytes) noexcept {
      if(!add(report.source_copy_bytes,bytes,work.err))return false;
      memory->note_copy(bytes);return true;
    };
    if(selected.fresh[0]||selected.fresh[1]){
      if(!part){
        if(partition_count>=65)return fail(work.err,errc::resource_limit,partition_count,"RS part partition limit reached");
        auto* allocation=memory->allocate(sizeof(part_partition),work.err);if(!allocation)return false;
        part=::new(allocation) part_partition{*memory};
        if(!other.push(part,work.err)){part->~part_partition();memory->deallocate(part);return false;}
        if(!copy(sizeof(part_partition*)))return false;
        ++partition_count;report.partition_count=partition_count;
      }
      if(!prepare_pins(pin_capacity,work.err)||!pin_source(incoming,work.err))return false;
      if(!copy(sizeof(rs_fold*)))return false;
      report.pinned_sources=pins.size()+uint64_t(context.usable());
      for(unsigned s=0;s<2;++s)if(selected.fresh[s]){
        if(!work.take()||!part->options[s].push({pins.size(),selected.child[s]},work.err)||!copy(sizeof(part_option)))return false;
        if(!selected.partition)report.slot_options[s]=part->options[s].size();
      }
    }
    report.derivations=derivations;return work.take(0);
  }
  bool finish_partitions(rs_part_family_metrics& report,error& err) noexcept {
    uint64_t offset{};
    for(uint64_t p=0;p<partition_count;++p){
      auto* part=partition(p);auto& declared=part->metrics;declared.derivation_offset=offset;
      for(unsigned s=0;s<2;++s){
        const auto option=part->options[s][0];const auto* pinned=source(option.source,err);if(!pinned)return false;
        declared.slot_leaves[s]=pinned->node(option.node)->clade.count;declared.slot_options[s]=part->options[s].size();
      }
      if(!checked_mul(declared.slot_options[0],declared.slot_options[1],declared.derivations)||
         !checked_add(offset,declared.derivations,offset))return fail(err,errc::overflow,p,"RS part partition ordinal overflows");
    }
    if(offset!=report.derivations)return fail(err,errc::invalid_graph,offset,"RS part partition count differs from its declared domain");
    return true;
  }
};
namespace {
struct left_cache_partition {rs_part_partition_metrics row{};uint64_t begin[2]{};};
struct left_cache_binding {rs_fold* source{};uint64_t node{};};
struct left_cache_entry {
  buffer<rs_context_detail::cost_row> rows;bool ready{};
  explicit left_cache_entry(memory_budget& memory) noexcept:rows{memory}{}
};
}
struct rs_part_left_cache::state {
  memory_budget* memory{};error pin_allocation_problem{};rs_fold carrier{};
  ogi::owned_object_array<rs_fold> pin_roots;buffer<left_cache_partition> partitions;
  // Ordered occurrences borrow distinct wrappers, including repeated backings.
  buffer<left_cache_binding> bindings[2];buffer<left_cache_entry*> entries;bool bound{};
  explicit state(memory_budget& m) noexcept:memory{&m},partitions{m},
    bindings{buffer<left_cache_binding>{m},buffer<left_cache_binding>{m}},entries{m}{}
  state(const state&)=delete;state& operator=(const state&)=delete;
  state(state&&)=delete;state& operator=(state&&)=delete;
  ~state(){
    for(auto* entry:entries)if(entry){entry->~left_cache_entry();memory->deallocate(entry);}
    bindings[0].clear();bindings[1].clear();pin_roots.reset();
  }
  bool prepare_pins(size_t capacity,error& err) noexcept {
    if(pin_roots.capacity())return pin_roots.capacity()==capacity?true:
      fail(err,errc::invalid_graph,capacity,"RS LEFT pin bank capacity differs");
    pin_allocation_problem={};
    const ogi::byte_callback_allocator provider{this,
      [](void* context,size_t bytes) noexcept -> void* {
        auto& value=*static_cast<state*>(context);
        return value.memory->allocate(bytes,value.pin_allocation_problem);
      },[](void* context,void* allocation) noexcept {
        static_cast<state*>(context)->memory->deallocate(allocation);
      }};
    const auto allocated=pin_roots.try_allocate(capacity,provider);
    if(allocated)return true;
    if(pin_allocation_problem.code!=errc::none){err=pin_allocation_problem;return false;}
    return fail(err,allocated.error()==ogi::resource_errc::arithmetic_overflow?errc::overflow:errc::resource_limit,
      capacity,"RS LEFT pin storage cannot be prepared");
  }
  rs_fold* pin_source(const rs_fold& source,error& err) noexcept {
    const auto root=pin_roots.try_emplace_back();
    if(!root){fail(err,errc::invalid_graph,pin_roots.size(),"RS LEFT pin prefix exceeds prepared storage");return nullptr;}
    auto* pin=*root;return pin->share_from(source,err)?pin:nullptr;
  }
};
rs_part_left_cache::~rs_part_left_cache(){if(data_){data_->~state();memory_->deallocate(data_);}}
void rs_part_left_cache::inspect(rs_part_left_cache_metrics& out) const noexcept {out=metrics_;}
bool rs_part_family::state_policy::try_retain(state* value) noexcept {
  return ogi::confined_ref_count_ops::try_retain(value->references);
}
void rs_part_family::state_policy::release(state* value) noexcept {
  if(ogi::confined_ref_count_ops::release_last(value->references)){
    auto* memory=value->memory;value->~state();memory->deallocate(value);
  }
}
rs_part_family::~rs_part_family()=default;
bool rs_part_family::usable() const noexcept{return data_&&data_->ready;}
bool rs_part_family::inspect(rs_part_family_metrics& report,error& err) const noexcept {
  if(!usable())return fail(err,errc::invalid_graph,0,"RS part family is unavailable");
  report=data_->metrics;report.sources_checked=source_count_;return true;
}
bool rs_part_family::inspect_partition(uint64_t partition,rs_part_partition_metrics& report,error& err) const noexcept {
  if(!usable()||partition>=data_->partition_count)return fail(err,errc::invalid_graph,partition,"RS part partition is unavailable");
  report=data_->partition(partition)->metrics;return true;
}
bool rs_part_family::inspect_option(uint64_t partition,uint64_t slot,uint64_t choice,rs_part_option_view& report,error& err) const noexcept {
  if(!usable())return fail(err,errc::invalid_graph,0,"RS part family is unavailable");
  const auto* part=data_->partition(partition);
  if(!part||slot>=2||choice>=part->options[slot].size())
    return fail(err,errc::invalid_graph,partition,"RS part option is unavailable");
  const auto option=part->options[slot][size_t(choice)];const auto* source=data_->source(option.source,err);
  if(!source)return false;
  report={source,option.node};return true;
}
bool rs_part_family::initialize(const rs_fold& anchor,uint64_t cut,const rs_fold* const* sources,size_t source_count,
    memory_budget& family,memory_budget& query,rs_part_family_limits limits,rs_part_family_metrics& report,error& err) noexcept {
  return initialize_selected(anchor,cut,sources,source_count,family,query,limits,report,false,seed_policy::verify_preparation,err);
}
bool rs_part_family::initialize_partitioned(const rs_fold& anchor,uint64_t cut,const rs_fold* const* sources,size_t source_count,
    memory_budget& family,memory_budget& query,rs_part_family_limits limits,rs_part_family_metrics& report,error& err) noexcept {
  return initialize_selected(anchor,cut,sources,source_count,family,query,limits,report,true,seed_policy::verify_preparation,err);
}
bool rs_part_family::append_from(const rs_part_family& previous,const rs_fold& incoming,
    memory_budget& family,memory_budget& query,rs_part_family_limits limits,
    rs_part_family_metrics& report,rs_part_family_append_metrics& fresh,error& err) noexcept {
  report={};fresh={};
  if(attempted_){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS part family initialized twice");}
  attempted_=true;fresh.attempted=true;fresh.sources_before=previous.source_count_;
  meter work{limits.kernel,fresh.work,fresh.cancelled,err};
  const auto copy=[&](uint64_t bytes) noexcept {
    if(!add(fresh.metadata_copy_bytes,bytes,err))return false;
    family.note_copy(bytes);return true;
  };
  const bool completed=[&]() noexcept {
    if(!work.take())return false;
    if(!previous.usable()||!previous.data_->metrics.seed_verified)
      return fail(err,errc::invalid_graph,0,"RS part append needs a complete verified immutable predecessor");
    if(previous.data_->memory!=&family||&family==&query)
      return fail(err,errc::invalid_graph,0,"RS part append needs the original family and distinct query budgets");
    if(!limits.kernel.tile_classes||!limits.max_options)
      return fail(err,errc::invalid_graph,0,"RS part append options/tile request is invalid");
    uint64_t count{};
    if(!checked_add(previous.source_count_,1,count))return fail(err,errc::overflow,0,"RS part append source count overflows");
    if(count>limits.max_sources)return fail(err,errc::resource_limit,count,"RS part source limit reached");
    if(previous.data_->partitioned&&count>64)
      return fail(err,errc::resource_limit,count,"RS partitioned part source limit reached");
    if(previous.data_->metrics.classes>limits.kernel.max_classes)
      return fail(err,errc::resource_limit,previous.data_->metrics.classes,"RS part append class limit reached");
    if(previous.data_->metrics.derivations>limits.max_derivations)
      return fail(err,errc::resource_limit,previous.data_->metrics.derivations,"RS part derivation limit reached");
    const auto* anchor=previous.data_->source(0,err);if(!anchor)return false;
    const auto guard=[&](const rs_fold& source) noexcept {
      if(!source.fixed_storage())return fail(err,errc::unsupported,0,"RS part donor must be fixed");
      if(&family==source.storage_->memory_||&query==source.storage_->memory_||
         &family==source.storage_->observation_owner_->memory_||&query==source.storage_->observation_owner_->memory_)
        return fail(err,errc::invalid_graph,0,"RS part family/query aliases a source budget");
      return true;
    };
    if(!guard(*anchor)||!guard(incoming))return false;
    for(const auto* pin:previous.data_->pins)if(!work.take()||!guard(*pin))return false;
    for(uint64_t p=0;p<previous.data_->partition_count;++p){
      if(!work.take())return false;
      const auto* part=previous.data_->partition(p);
      for(unsigned side=0;side<2;++side)if(part->options[side].size()>limits.max_options)
        return fail(err,errc::resource_limit,side,"RS part option limit reached");
    }
    rs_compat_metrics compatibility{};
    const bool compatible=anchor->compatible_with(incoming,query,
      {limits.kernel.work.max_work-fresh.work},compatibility,err);
    fresh.compatibility_work=compatibility.work;
    if(!add(fresh.work,compatibility.work,err)||!compatible||!work.take(0))return false;
    if(!compatibility.compatible)
      return fail(err,errc::unsupported,previous.source_count_,"RS part donor observations differ from the full carrier domain");
    source_selection selection{};const auto classification_begin=fresh.work;
    const bool classified=previous.data_->classify(*anchor,previous.data_->metrics.anchor_cut,incoming,previous.source_count_,query,selection,work);
    fresh.classification_work=fresh.work-classification_begin;
    if(!classified)return false;
    report=previous.data_->metrics;if(!copy(sizeof(report)))return false;
    const bool unchanged=!selection.fresh[0]&&!selection.fresh[1];
    if(unchanged){
      if(!work.take())return false;
      if(!data_.try_share_from(previous.data_))return fail(err,errc::resource_limit,0,"RS part family reference count exhausted");
      if(!copy(sizeof(state*)))return false;
    }else{
      if(previous.data_->pins.size()==__SIZE_MAX__)
        return fail(err,errc::overflow,0,"RS part append pin capacity overflows");
      const auto pin_capacity=previous.data_->pins.size()+size_t{1};
      auto* allocation=family.allocate(sizeof(state),err);if(!allocation)return false;
      data_.reset_adopt(::new(allocation) state{family});data_->partitioned=previous.data_->partitioned;
      if(!work.take()||!data_->context.share_ready_from(previous.data_->context,err)||!copy(sizeof(rs_context*)))return false;
      if(!data_->prepare_pins(pin_capacity,err))return false;
      for(const auto* old:previous.data_->pins){
        if(!work.take())return false;
        if(!data_->pin_source(*old,err))return false;
        if(!copy(sizeof(rs_fold*))||!add(report.source_copy_bytes,sizeof(rs_fold*),err))return false;
      }
      for(uint64_t p=0;p<previous.data_->partition_count;++p){
        if(!work.take())return false;
        part_partition* part=&data_->first;
        if(p){
          auto* part_allocation=family.allocate(sizeof(part_partition),err);if(!part_allocation)return false;
          part=::new(part_allocation) part_partition{family};
          if(!data_->other.push(part,err)){part->~part_partition();family.deallocate(part);return false;}
          if(!copy(sizeof(part_partition*))||!add(report.source_copy_bytes,sizeof(part_partition*),err))return false;
        }
        const auto* old=previous.data_->partition(p);part->metrics=old->metrics;
        if(!copy(sizeof(part->metrics)))return false;
        for(unsigned side=0;side<2;++side)for(const auto option:old->options[side]){
          if(!work.take()||!part->options[side].push(option,err)||!copy(sizeof(part_option))||
             !add(report.source_copy_bytes,sizeof(part_option),err))return false;
        }
      }
      data_->partition_count=previous.data_->partition_count;
      const auto before_copy=report.source_copy_bytes;
      if(!data_->add_source(incoming,previous.source_count_,selection,pin_capacity,limits,report,work)){
        // add_source already charged its successful explicit metadata copies.
        if(!add(fresh.metadata_copy_bytes,report.source_copy_bytes-before_copy,err))return false;
        return false;
      }
      if(!add(fresh.metadata_copy_bytes,report.source_copy_bytes-before_copy,err)||!data_->finish_partitions(report,err))return false;
      if(!add(report.work,fresh.work,err)||!add(report.compatibility_work,fresh.compatibility_work,err)||
         !add(report.dedup_work,fresh.classification_work,err))return false;
      report.sources_checked=count;report.prepared=report.seed_verified=true;report.cancelled=false;report.status=rs_status::ready;
      data_->metrics=report;if(!copy(sizeof(report)))return false;
    }
    if(!work.take(0))return false;
    source_count_=count;report.sources_checked=count;
    if(!unchanged)data_->ready=true;
    fresh.sources_after=count;fresh.family_reused=unchanged;fresh.context_reused=fresh.seed_reused=true;
    fresh.context_rows_reused=previous.data_->context.row_count();
    fresh.new_options=uint64_t(selection.fresh[0])+uint64_t(selection.fresh[1]);
    fresh.new_partitions=uint64_t(selection.partition==none);
    fresh.completed=true;return true;
  }();
  if(!completed){
    data_.clear();source_count_=0;
    report={};report.status=part_failure(err);report.cancelled=fresh.cancelled;
    fresh.completed=fresh.family_reused=fresh.context_reused=fresh.seed_reused=false;
    fresh.sources_after=fresh.context_rows_reused=fresh.new_options=fresh.new_partitions=0;
  }
  return completed;
}
bool rs_part_family::initialize_selected(const rs_fold& anchor,uint64_t cut,const rs_fold* const* sources,size_t source_count,
    memory_budget& family,memory_budget& query,rs_part_family_limits limits,rs_part_family_metrics& report,
    bool partitioned,seed_policy seed,error& err,const rs_context* inside_source,
    rs_context_inside_reuse_metrics* reuse,const rs_context* auxiliary_inside,rs_context* owned_context,
    active_profile* profile,const profile_binding* binding,profile_role role) noexcept {
  report={};report.anchor_cut=cut;
  if(attempted_){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS part family initialized twice");}
  attempted_=true;
  const bool topology_only=seed==seed_policy::topology_only;
  if(topology_only&&(inside_source||reuse||auxiliary_inside||owned_context||profile||binding||role!=profile_role::none)){
    report.status=rs_status::invalid;return fail(err,errc::invalid_graph,cut,"RS topology-only binding cannot import context authority");
  }
  if(owned_context){
    if(seed!=seed_policy::immediate_search||inside_source||reuse||auxiliary_inside||profile){
      report.status=rs_status::invalid;return fail(err,errc::invalid_graph,cut,"RS paired context is private to pending original families");
    }
    if(!owned_context->inspect(report.context,err)){report.status=part_failure(err);return false;}
    report.context_work=report.work=report.context.work;
  }
  if(!anchor.fixed_storage()){report.status=rs_status::unsupported;return fail(err,errc::unsupported,0,"RS part needs one fixed carrier");}
  const auto guard=[&](const rs_fold& source) noexcept {
    if(!source.fixed_storage())return fail(err,errc::unsupported,0,"RS part donor must be fixed");
    if(&family==&query||&family==source.storage_->memory_||&query==source.storage_->memory_||
       &family==source.storage_->observation_owner_->memory_||&query==source.storage_->observation_owner_->memory_)
      return fail(err,errc::invalid_graph,0,"RS part family/query aliases a source budget");
    return true;
  };
  report.classes=anchor.observations().class_count();report.sites=anchor.observations().site_count();
  report.logical_leaves=anchor.observations().leaf_count();meter work{limits.kernel,report.work,report.cancelled,err};
  const bool prepared=[&]() noexcept {
    if(!work.take())return false;
    if(!guard(anchor))return false;
    if(!limits.kernel.tile_classes||!limits.max_options||(!sources&&source_count))
      return fail(err,errc::invalid_graph,source_count,"RS part source/options/tile request is invalid");
    if(source_count>limits.max_sources)return fail(err,errc::resource_limit,source_count,"RS part source limit reached");
    if(partitioned&&source_count>64)return fail(err,errc::resource_limit,source_count,"RS partitioned part source limit reached");
    if(cut>=anchor.node_count()||cut==anchor.root())return fail(err,errc::unsupported,cut,"RS part anchor must be a proper internal clade");
    uint64_t anchor_children[2]{};if(!children(anchor,cut,anchor_children,work))return false;
    for(size_t i=0;i<source_count;++i){
      if(!work.take())return false;
      if(!sources[i])return fail(err,errc::invalid_graph,i,"RS part donor is null");
      if(!guard(*sources[i]))return false;
    }
    if(topology_only&&source_count==__SIZE_MAX__)
      return fail(err,errc::overflow,source_count,"RS topology-only pin capacity overflows");
    const auto pin_capacity=source_count+size_t(topology_only);
    auto* allocation=family.allocate(sizeof(state),err);
    if(!allocation)return false;
    data_.reset_adopt(::new(allocation) state{family});data_->partitioned=partitioned;
    if(topology_only){
      if(!work.take())return false;
      if(!data_->prepare_pins(pin_capacity,err)||!data_->pin_source(anchor,err))return false;
      if(!add(report.source_copy_bytes,sizeof(rs_fold*),err))return false;
      family.note_copy(sizeof(rs_fold*));report.part_leaves=anchor.node(cut)->clade.count;report.pinned_sources=1;
    }else{
      auto context_limits=limits.kernel;context_limits.work.max_work=limits.kernel.work.max_work-report.work;
      bool context{};
      if(owned_context){
        if(!work.take())return false;
        context=data_->context.adopt_pair_context(*owned_context,anchor,cut,family,err);
      }else{
        context=inside_source?
          data_->context.initialize_selected(anchor,cut,family,query,context_limits,report.context,err,inside_source,reuse,auxiliary_inside,profile,binding,role):
          data_->context.initialize(anchor,cut,family,query,context_limits,report.context,err);
        if(!add(report.work,report.context.work,err))return false;
        report.context_work=report.context.work;
      }
      if(!context||!work.take(0))return false;
      report.part_leaves=report.context.part_leaves;report.pinned_sources=1;
    }
    if(seed==seed_policy::verify_preparation){
      const bool seeded=anchor.score({limits.kernel.work.max_work-report.work},report.seed_verification,err,&query);
      if(!add(report.work,report.seed_verification.work,err)||!seeded||!work.take(0))return false;
      if(report.seed_verification.score!=report.context.identity_total||report.seed_verification.ua_score!=report.context.baseline_ua)
        return fail(err,errc::invalid_graph,cut,"RS part seed/context TOTAL/UA disagree");
      report.seed_score=report.seed_verification.score;report.seed_ua_score=report.seed_verification.ua_score;report.seed_verified=true;
    }
    const auto copy=[&](uint64_t bytes) noexcept {
      if(!add(report.source_copy_bytes,bytes,err))return false;
      family.note_copy(bytes);return true;
    };
    for(unsigned s=0;s<2;++s){
      if(!work.take()||!data_->first.options[s].push({0,anchor_children[s]},err)||!copy(sizeof(part_option)))return false;
      report.slot_leaves[s]=anchor.node(anchor_children[s])->clade.count;report.slot_options[s]=1;
    }
    report.partition_count=1;report.derivations=1;
    for(size_t i=0;i<source_count;++i){
      if(!work.take()||!add(report.sources_checked,1,err))return false;
      const auto& source=*sources[i];rs_compat_metrics compatibility{};
      const bool compatible=anchor.compatible_with(source,query,{limits.kernel.work.max_work-report.work},compatibility,err);
      if(!add(report.work,compatibility.work,err)||!add(report.compatibility_work,compatibility.work,err))return false;
      if(!compatible||!work.take(0))return false;
      if(!compatibility.compatible)return fail(err,errc::unsupported,i,"RS part donor observations differ from the full carrier domain");
      const auto dedup_begin=report.work;
      source_selection selection{};
      const bool selected=data_->classify(anchor,cut,source,i,query,selection,work)&&
        data_->add_source(source,i,selection,pin_capacity,limits,report,work);
      if(!add(report.dedup_work,report.work-dedup_begin,err)||!selected)return false;
    }
    if(!data_->finish_partitions(report,err))return false;
    if(report.derivations>limits.max_derivations)
      return fail(err,errc::resource_limit,report.derivations,"RS part derivation limit reached");
    return work.take(0);
  }();
  report.cancelled=report.cancelled||report.context.cancelled;
  report.status=prepared?rs_status::ready:part_failure(err);report.prepared=prepared;
  if(prepared){data_->metrics=report;data_->ready=seed==seed_policy::verify_preparation;source_count_=source_count;}
  return prepared;
}
bool rs_part_family::bind_scaffold(const rs_fold& carrier,const rs_fold* const* sources,size_t source_count,
    const rs_scaffold_part* parts,size_t part_count,memory_budget& memory,memory_budget& query,
    rs_part_family_limits limits,rs_scaffold_detail::domain& domain,rs_scaffold_metrics& report,
    error& err,rs_scaffold_trace* trace) noexcept {
  return bind_closed_parts(carrier,sources,source_count,parts,part_count,memory,query,limits,domain,report,err,trace,true);
}
bool rs_part_family::bind_closed_parts(const rs_fold& carrier,const rs_fold* const* sources,size_t source_count,
    const rs_scaffold_part* parts,size_t part_count,memory_budget& memory,memory_budget& query,
    rs_part_family_limits limits,rs_scaffold_detail::domain& domain,rs_scaffold_metrics& report,
    error& err,rs_scaffold_trace* trace,bool disjoint) noexcept {
  meter work{limits.kernel,report.work,report.cancelled,err};
  if(!work.take())return false;
  if((part_count&&!parts)||(source_count&&!sources))
    return fail(err,errc::invalid_graph,0,"RS scaffold input span is unavailable");
  if(source_count>limits.max_sources||source_count>64)
    return fail(err,errc::resource_limit,source_count,"RS scaffold source limit reached");
  const auto guard=[&](const rs_fold& source) noexcept {
    if(!work.take())return false;
    if(!source.fixed_storage())return fail(err,errc::unsupported,0,"RS scaffold needs fixed carrier and donors");
    if(&memory==source.storage_->memory_||&query==source.storage_->memory_||
       &memory==source.storage_->observation_owner_->memory_||&query==source.storage_->observation_owner_->memory_||
       (trace&&(trace->memory==source.storage_->memory_||trace->memory==source.storage_->observation_owner_->memory_)))
      return fail(err,errc::invalid_graph,0,"RS scaffold storage aliases a source backing");
    return true;
  };
  if(!guard(carrier))return false;
  for(size_t s=0;s<source_count;++s){
    if(!sources[s])return fail(err,errc::invalid_graph,s,"RS scaffold donor is unavailable");
    if(!guard(*sources[s]))return false;
  }
  // A fixed tree's closed clades are nested or disjoint. A canonical terminal
  // claimed twice detects duplicates, nesting and every other overlap once.
  buffer<uint8_t> occupied{query,true};
  if(!occupied.resize(size_t(disjoint?carrier.observations().leaf_count():carrier.node_count()),err))return false;
  for(size_t p=0;p<part_count;++p){
    if(!work.take())return false;
    const auto cut=parts[p].cut;
    if(cut==carrier.root()||cut>=carrier.node_count())
      return fail(err,errc::unsupported,cut,"RS scaffold ports must be proper internal clades");
    uint64_t child[2]{};if(!children(carrier,cut,child,work))return false;
    if(disjoint){
      auto members=carrier.begin_clade(cut);uint64_t rank{},seen{};
      while(carrier.next_clade(members,rank)){
        if(!work.take())return false;
        if(rank>=occupied.size()||occupied[size_t(rank)])
          return fail(err,errc::unsupported,cut,"RS scaffold ports must be pairwise disjoint");
        occupied[size_t(rank)]=1;++seen;
      }
      if(seen!=carrier.node(cut)->clade.count)
        return fail(err,errc::invalid_graph,cut,"RS scaffold port member count is invalid");
    }else{
      if(occupied[size_t(cut)])return fail(err,errc::unsupported,cut,"RS chart ports must be unique");
      occupied[size_t(cut)]=1;
    }
  }
  // Even an identity-only scaffold validates supplied donors instead of
  // silently accepting a different observation or policy domain.
  if(!part_count)for(size_t s=0;s<source_count;++s){
    rs_compat_metrics compatible{};
    const bool checked=carrier.compatible_with(*sources[s],query,
      {limits.kernel.work.max_work-report.work},compatible,err);
    if(!add(report.work,compatible.work,err)||!add(report.sources_checked,1,err)||!checked||!work.take(0))return false;
    if(!compatible.compatible)return fail(err,errc::unsupported,s,"RS scaffold donor observations differ");
  }
  report.requested_identity=true;report.count_available=true;report.derivations=1;
  const auto copy=[&](uint64_t bytes) noexcept {
    if(!add(report.source_copy_bytes,bytes,err))return false;
    memory.note_copy(bytes);return true;
  };
  for(size_t p=0;p<part_count;++p){
    if(!work.take())return false;
    auto* allocation=memory.allocate(sizeof(rs_part_family),err);if(!allocation)return false;
    auto* family=::new(allocation) rs_part_family{};
    if(!domain.families.push(family,err)){family->~rs_part_family();memory.deallocate(family);return false;}
    if(!copy(sizeof(rs_part_family*)))return false;
    auto remaining=limits;remaining.kernel.work.max_work-=report.work;
    rs_part_family_metrics bound{};
    const bool prepared=family->initialize_selected(carrier,parts[p].cut,sources,source_count,memory,query,
      remaining,bound,true,seed_policy::topology_only,err);
    report.cancelled=report.cancelled||bound.cancelled;
    if(!add(report.work,bound.work,err)||!add(report.source_copy_bytes,bound.source_copy_bytes,err)||
       !add(report.sources_checked,bound.sources_checked,err)||!add(report.pinned_sources,bound.pinned_sources,err)||
       !prepared||!work.take(0))return false;
    if(family->usable()||family->data_->context.usable()||bound.seed_verified||bound.seed_verification.completed)
      return fail(err,errc::invalid_graph,p,"RS scaffold topology binding acquired scoring authority");
    const auto& request=parts[p];
    const auto* selected=family->data_->partition(request.partition);
    if(!selected||request.left>=selected->options[0].size()||request.right>=selected->options[1].size())
      return fail(err,errc::unsupported,p,"RS scaffold requested tuple is outside its part language");
    rs_scaffold_detail::port port{request,bound.part_leaves,domain.partitions.size(),bound.partition_count,bound.derivations};
    if(!domain.ports.push(port,err)||!copy(sizeof(port)))return false;
    for(uint64_t j=0;j<bound.partition_count;++j){
      if(!work.take())return false;
      const auto* row=family->data_->partition(j);rs_scaffold_detail::partition partition{};
      partition.metrics=row->metrics;
      for(unsigned slot=0;slot<2;++slot){
        partition.begin[slot]=domain.options.size();partition.count[slot]=row->options[slot].size();
        for(const auto& option:row->options[slot]){
          if(!work.take())return false;
          const auto* source=family->data_->source(option.source,err);if(!source)return false;
          if(!domain.options.push({source,option.node},err)||!copy(sizeof(rs_scaffold_detail::option)))return false;
        }
        if(!add(report.slot_options,partition.count[slot],err))return false;
      }
      if(!domain.partitions.push(partition,err)||!copy(sizeof(partition))||!add(report.partitions,1,err))return false;
      if(trace){
        rs_scaffold_partition_metrics value{};value.part=p;value.partition=j;
        for(unsigned slot=0;slot<2;++slot){value.slot_leaves[slot]=row->metrics.slot_leaves[slot];value.slot_options[slot]=row->metrics.slot_options[slot];}
        value.derivation_offset=row->metrics.derivation_offset;value.derivations=row->metrics.derivations;
        if(!work.take()||!trace->partitions.push(value,err)||!add(trace->copy_bytes,sizeof(value),err))return false;
        trace->memory->note_copy(sizeof(value));
      }
    }
    if(trace){
      rs_scaffold_part_metrics value{};value.requested=request;value.ordinal=p;value.part_leaves=port.leaves;
      value.partition_begin=port.partition_begin;value.partition_count=port.partition_count;value.derivations=port.derivations;
      if(!work.take()||!trace->parts.push(value,err)||!add(trace->copy_bytes,sizeof(value),err))return false;
      trace->memory->note_copy(sizeof(value));
    }
    if(report.count_available){
      uint64_t product{};
      if(checked_mul(report.derivations,bound.derivations,product))report.derivations=product;
      else{report.count_available=false;report.derivations=0;}
    }
    report.requested_identity=report.requested_identity&&!request.partition&&!request.left&&!request.right;
    ++report.parts_completed;
  }
  report.domain_complete=true;
  return work.take(0);
}
bool rs_part_family::score_display(uint64_t left,uint64_t right,memory_budget& query,rs_context_limits limits,
    rs_part_display_metrics& report,error& err) const noexcept {
  return score_display(0,left,right,query,limits,report,err);
}
bool rs_part_family::score_display(uint64_t partition,uint64_t left,uint64_t right,memory_budget& query,rs_context_limits limits,
    rs_part_display_metrics& report,error& err) const noexcept {
  return score_display_selected(false,partition,left,right,query,limits,report,err);
}
bool rs_part_family::score_display_selected(bool pending,uint64_t partition,uint64_t left,uint64_t right,
    memory_budget& query,rs_context_limits limits,rs_part_display_metrics& report,error& err) const noexcept {
  report={};report.partition=partition;report.choices[0]=left;report.choices[1]=right;
  if(pending?(!data_||data_->ready||!data_->metrics.prepared||data_->metrics.seed_verified):!usable()){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS part family is unavailable");}
  report.classes=data_->metrics.classes;report.sites=data_->metrics.sites;
  report.logical_leaves=data_->metrics.logical_leaves;report.part_leaves=data_->metrics.part_leaves;
  const auto* anchor=data_->source(0,err);if(!anchor){report.status=rs_status::invalid;return false;}
  const auto guard=[&](const rs_fold& source) noexcept {
    if(&query==data_->memory||&query==source.storage_->memory_||&query==source.storage_->observation_owner_->memory_)
      return fail(err,errc::invalid_graph,0,"RS part display needs private query storage");
    return true;
  };
  meter work{limits,report.work,report.cancelled,err};uint64_t total{};
  const bool completed=[&]() noexcept {
    if(!work.take()||!guard(*anchor))return false;
    for(const auto* pin:data_->pins)if(!work.take()||!guard(*pin))return false;
    if(!limits.tile_classes)return fail(err,errc::invalid_graph,0,"RS part tile width must be positive");
    if(report.classes>limits.max_classes)return fail(err,errc::resource_limit,report.classes,"RS part class limit reached");
    const auto* part=data_->partition(partition);
    if(!part||left>=part->options[0].size()||right>=part->options[1].size())
      return fail(err,errc::invalid_graph,0,"RS part display choice is outside its declared slot");
    if(!checked_mul(left,part->options[1].size(),report.partition_derivation)||
       !checked_add(report.partition_derivation,right,report.partition_derivation)||
       !checked_add(part->metrics.derivation_offset,report.partition_derivation,report.derivation))
      return fail(err,errc::overflow,0,"RS part display ordinal overflows");
    const auto a=part->options[0][size_t(left)],b=part->options[1][size_t(right)];
    const auto* ls=data_->source(a.source,err);if(!ls)return false;
    const auto* rs=data_->source(b.source,err);if(!rs)return false;
    rs_context_detail::fixed_tree lt{query},rt{query};
    if(!rs_context_detail::prepare_tree(*ls,a.node,a.node,lt,work)||
       !rs_context_detail::prepare_tree(*rs,b.node,b.node,rt,work))return false;
    const auto width=report.classes<limits.tile_classes?report.classes:limits.tile_classes;
    uint64_t lc{},rc{};
    if(!width||!checked_mul(lt.nodes.size(),width,lc)||!checked_mul(rt.nodes.size(),width,rc)||
       lc>__SIZE_MAX__||rc>__SIZE_MAX__||width>__SIZE_MAX__)
      return fail(err,errc::overflow,0,"RS part display tile span overflows");
    buffer<rs_context_detail::message> lm{query,true},rm{query,true};buffer<rs_context_detail::cost_row> raw{query,true};
    if(!lm.resize(size_t(lc),err)||!rm.resize(size_t(rc),err)||!raw.resize(size_t(width),err))return false;
    report.max_tile_classes=width;
    for(uint64_t first=0;first<report.classes;){
      if(!work.take())return false;
      ++report.tiles;const auto remaining=report.classes-first,columns=remaining<width?remaining:width;
      if(!rs_context_detail::inside_tile(*anchor,anchor->observations(),lt,first,columns,width,lm,raw,work,report.node_class_cells)||
         !rs_context_detail::inside_tile(*anchor,anchor->observations(),rt,first,columns,width,rm,raw,work,report.node_class_cells))return false;
      for(uint64_t c=0;c<columns;++c){
        if(!work.take())return false;
        const auto* context=data_->context.row(first+c);const auto* cls=anchor->observations().class_info(first+c);
        if(!context||!cls||context->class_id!=first+c||context->representative_site!=cls->representative_site||
           context->weight!=cls->weight||context->reference!=cls->reference)
          return fail(err,errc::invalid_graph,first+c,"RS part context/class binding differs");
        auto best=none;
        for(unsigned state=0;state<4;++state){
          if(!work.take())return false;
          uint64_t x{},y{},sum{};
          if(!response(lm[size_t(c)],state,x,err)||!response(rm[size_t(c)],state,y,err)||
             !rs_context_detail::sum_cost(x,y,sum,err)||!rs_context_detail::sum_cost(sum,context->incoming[state],sum,err))return false;
          if(sum<best)best=sum;
        }
        if(best==none)return fail(err,errc::invalid_graph,first+c,"RS part display has no feasible state");
        uint64_t weighted{};
        if(!checked_mul(best,cls->weight,weighted)||!checked_add(total,weighted,total))
          return fail(err,errc::overflow,first+c,"RS part display weighted total overflows");
      }
      if(!work.take(0))return false;
      first+=columns;report.classes_completed=first;
    }
    return work.take(0);
  }();
  report.status=completed?rs_status::complete:part_failure(err);report.completed=completed;
  if(completed)report.contextual_total=total;
  return completed;
}
bool rs_part_family::materialize_display(uint64_t left,uint64_t right,rs_fold& destination,const load_options& output,
    memory_budget& query,rs_context_limits limits,rs_part_display_metrics& report,error& err) const noexcept {
  return materialize_display(0,left,right,destination,output,query,limits,report,err);
}
bool rs_part_family::materialize_display(uint64_t partition,uint64_t left,uint64_t right,rs_fold& destination,const load_options& output,
    memory_budget& query,rs_context_limits limits,rs_part_display_metrics& report,error& err) const noexcept {
  return materialize_selected(display_finish::owned_verified,partition,left,right,destination,output,query,limits,report,err);
}
bool rs_part_family::materialize_selected(display_finish finish,uint64_t partition,uint64_t left,uint64_t right,
    rs_fold& destination,const load_options& output,memory_budget& query,rs_context_limits limits,
    rs_part_display_metrics& report,error& err) const noexcept {
  report={};report.partition=partition;report.choices[0]=left;report.choices[1]=right;
  if(destination.attempted_){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS part output initialized twice");}
  destination.attempted_=true;
  if(!usable()){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS part family is unavailable");}
  const auto* anchor=data_->source(0,err);if(!anchor){report.status=rs_status::invalid;return false;}
  const auto guard=[&](const rs_fold& source) noexcept {
    if(!output.memory||output.memory==&query||output.memory==data_->memory||output.memory==source.storage_->memory_||
       output.memory==source.storage_->observation_owner_->memory_)
      return fail(err,errc::invalid_graph,0,"RS part output needs a distinct private budget");
    return true;
  };
  const bool completed=[&]() noexcept {
    if(!guard(*anchor))return false;
    for(const auto* pin:data_->pins)if(!guard(*pin))return false;
    if(output.root_boundary.storage||output.root_boundary.genome.id||output.root_boundary.genome.count)
      return fail(err,errc::unsupported,0,"RS part output retains the original fixed reference UA");
    rs_part_display_metrics scored{};const bool exact=score_display(partition,left,right,query,limits,scored,err);
    report=scored;report.completed=false;
    if(!exact)return false;
    const auto* part=data_->partition(partition);
    meter work{limits,report.work,report.cancelled,err};
    rs_envelope_limits emit_limits{.work=limits.work,.max_classes=limits.max_classes,.tile_classes=limits.tile_classes,
      .cancellation=limits.cancellation,.retain_rows=false};
    rs_envelope_detail::meter emit_work{emit_limits,report.work,report.cancelled,err};
    struct input {uint64_t source{},node{};};buffer<input> pending{query,true};rs_materialize_detail::tree selected{query};
    uint64_t replacements{};
    if(anchor->node_count()>output.max_nodes||anchor->node_count()-1>output.max_edges)
      return fail(err,errc::resource_limit,anchor->node_count(),"RS part whole output record limit reached");
    if(!work.take()||!pending.push({0,anchor->root()},err))return false;
    query.note_copy(sizeof(input));
    for(size_t id=0;id<pending.size();++id){
      if(!work.take())return false;
      const auto current=pending[id];const auto* source=data_->source(current.source,err);if(!source)return false;
      const auto* node=source->node(current.node);if(!node)return fail(err,errc::invalid_graph,current.node,"RS part snapshot form is invalid");
      rs_materialize_detail::node result{};result.logical_leaf=node->logical_leaf;result.children_begin=selected.children.size();
      const bool replace=current.source==0&&current.node==data_->metrics.anchor_cut;
      uint64_t child_count{};const rs_fold_partition* partition{};
      if(replace){child_count=2;++replacements;}
      else if(node->logical_leaf==none){
        if(node->partition_count!=1)return fail(err,errc::unsupported,current.node,"RS part snapshot source is not fixed");
        partition=source->partition(node->partitions_begin);
        if(!partition||partition->slot_count<2)return fail(err,errc::invalid_graph,current.node,"RS part snapshot partition is invalid");
        child_count=partition->slot_count;
      }else if(node->partition_count)return fail(err,errc::invalid_graph,current.node,"RS part snapshot terminal has partitions");
      for(uint64_t s=0;s<child_count;++s){
        if(!work.take())return false;
        input child{};
        if(replace){const auto option=part->options[s][size_t(report.choices[s])];child={option.source,option.node};}
        else{
          const auto* slot=source->slot(partition->slots_begin+s);
          if(!slot||slot->alternative_count!=1)return fail(err,errc::unsupported,current.node,"RS part snapshot source has choices");
          child={current.source,source->alternative(slot->alternatives_begin)};
          if(child.node>=current.node)return fail(err,errc::invalid_graph,current.node,"RS part snapshot child order is invalid");
        }
        if(pending.size()>=anchor->node_count())return fail(err,errc::invalid_graph,pending.size(),"RS part snapshot exceeds the whole carrier");
        const auto next=pending.size();
        if(!pending.push(child,err)||!selected.children.push(next,err))return false;
        query.note_copy(sizeof(input)+sizeof(uint64_t));
      }
      result.child_count=child_count;if(!selected.nodes.push(result,err))return false;
    }
    if(replacements!=1||selected.nodes.size()!=anchor->node_count())
      return fail(err,errc::invalid_graph,replacements,"RS part snapshot did not replace one whole-clade anchor");
    rs_joint_metrics staged{};
    const bool emitted=destination.emit_fixed_tree(*anchor,selected,output,query,emit_work,staged,rs_normalization::explicit_binary,err);
    report.materialized_nodes=staged.materialized_nodes;report.materialized_clade_members=staged.materialized_clade_members;
    report.topology_copy_bytes=staged.topology_copy_bytes;
    if(!emitted||!work.take(0))return false;
    if(finish==display_finish::immediate_selection)return true;
    const bool verified=destination.score({limits.work.max_work-report.work},report.verification,err,&query);
    if(!add(report.work,report.verification.work,err)||!verified||!work.take(0))return false;
    if(report.verification.score!=report.contextual_total)
      return fail(err,errc::invalid_graph,report.derivation,"RS part contextual/materialized TOTAL differs");
    if(!partition&&!left&&!right&&(report.verification.score!=data_->metrics.seed_score||report.verification.ua_score!=data_->metrics.seed_ua_score))
      return fail(err,errc::invalid_graph,0,"RS part identity TOTAL/UA differs from the verified scaffold");
    report.score=report.verification.score;report.ua_score=report.verification.ua_score;return true;
  }();
  report.status=completed?rs_status::complete:part_failure(err);
  report.completed=report.materialized=completed;report.verified=completed&&finish==display_finish::owned_verified;
  if(!completed){
    rs_fold::release_backing(destination.storage_);destination.storage_=nullptr;
    report.contextual_total=report.score=report.ua_score=0;report.verification.completed=false;
    report.verification.score=report.verification.ua_score=0;
    if(report.verification.prepared)report.verification.status=report.status;
  }
  return completed;
}
template<unsigned Count>
bool rs_part_family::materialize_disjoint_product(display_finish finish,const rs_part_family* const (&families)[Count],
    const rs_part_pair_choice* choices,rs_fold& destination,const load_options& output,memory_budget& query,
    rs_context_limits limits,pair_display& report,error& err) const noexcept {
  static_assert(Count==2||Count==3);
  report={};destination.attempted_=true;
  const auto* carrier=data_->source(0,err);if(!carrier)return false;
  meter work{limits,report.work,report.cancelled,err};
  rs_envelope_limits emit_limits{.work=limits.work,.max_classes=limits.max_classes,.tile_classes=limits.tile_classes,
    .cancellation=limits.cancellation,.retain_rows=false};
  rs_envelope_detail::meter emit_work{emit_limits,report.work,report.cancelled,err};
  // scaffold distinguishes original carrier nodes from selected donor nodes,
  // even when an identity option borrows that same carrier backing.
  struct input {const rs_fold* source{};uint64_t node{};bool scaffold{};};
  buffer<input> pending{query,true};rs_materialize_detail::tree selected{query};uint64_t replacements[Count]{};
  if(!work.take()||!pending.push({carrier,carrier->root(),true},err))return false;
  query.note_copy(sizeof(input));
  for(size_t id=0;id<pending.size();++id){
    if(!work.take())return false;
    const auto current=pending[id];const auto* node=current.source->node(current.node);
    if(!node)return fail(err,errc::invalid_graph,current.node,Count==2?"RS part pair snapshot form is invalid":"RS part triple snapshot form is invalid");
    unsigned replaced=Count;
    if(current.scaffold)for(unsigned side=0;side<Count;++side)
      if(current.node==families[side]->data_->metrics.anchor_cut){replaced=side;++replacements[side];}
    const rs_fold_partition* partition{};uint64_t child_count{};
    if(replaced<Count)child_count=2;
    else if(node->logical_leaf==none){
      if(node->partition_count!=1)return fail(err,errc::unsupported,current.node,Count==2?"RS part pair source is not fixed":"RS part triple source is not fixed");
      partition=current.source->partition(node->partitions_begin);
      if(!partition||partition->slot_count!=2)return fail(err,errc::unsupported,current.node,Count==2?"RS part pair source is not binary":"RS part triple source is not binary");
      child_count=2;
    }else if(node->partition_count)return fail(err,errc::invalid_graph,current.node,Count==2?"RS part pair terminal has partitions":"RS part triple terminal has partitions");
    rs_materialize_detail::node emitted{};emitted.logical_leaf=node->logical_leaf;emitted.children_begin=selected.children.size();
    for(uint64_t slot=0;slot<child_count;++slot){
      if(!work.take())return false;
      input child{};
      if(replaced<Count){
        const auto* family=families[replaced];const auto& choice=choices[replaced];
        const auto* part=family->data_->partition(choice.partition);
        const auto option=part->options[slot][size_t(slot?choice.right:choice.left)];
        child={family->data_->source(option.source,err),option.node,false};if(!child.source)return false;
      }else{
        const auto* entry=current.source->slot(partition->slots_begin+slot);
        if(!entry||entry->alternative_count!=1)return fail(err,errc::unsupported,current.node,Count==2?"RS part pair child has choices":"RS part triple child has choices");
        child={current.source,current.source->alternative(entry->alternatives_begin),current.scaffold};
        if(child.node>=current.node)return fail(err,errc::invalid_graph,current.node,Count==2?"RS part pair child order is invalid":"RS part triple child order is invalid");
      }
      if(pending.size()>=carrier->node_count())return fail(err,errc::invalid_graph,pending.size(),Count==2?"RS part pair exceeds whole carrier":"RS part triple exceeds whole carrier");
      const auto next=pending.size();if(!pending.push(child,err)||!selected.children.push(next,err))return false;
      query.note_copy(sizeof(input)+sizeof(uint64_t));
    }
    emitted.child_count=child_count;if(!selected.nodes.push(emitted,err))return false;
  }
  bool complete=selected.nodes.size()==carrier->node_count();
  for(unsigned side=0;side<Count;++side)complete=complete&&replacements[side]==1;
  if(!complete)return fail(err,errc::invalid_graph,0,Count==2?
    "RS part pair must replace both whole clades once":"RS part triple must replace all whole clades once");
  rs_joint_metrics staged{};const bool emitted=destination.emit_fixed_tree(*carrier,selected,output,query,emit_work,staged,rs_normalization::explicit_binary,err);
  report.materialized_nodes=staged.materialized_nodes;report.materialized_clade_members=staged.materialized_clade_members;
  report.topology_copy_bytes=staged.topology_copy_bytes;
  if(!emitted||!work.take(0))return false;
  // Only the owning immediate AB/C operation can defer this duplicate
  // score; its NEW SELECT whole check runs before any local UB/activation.
  if constexpr(Count==2)if(finish==display_finish::immediate_selection)return true;
  const bool scored=destination.score({limits.work.max_work-report.work},report.verification,err,&query);
  return add(report.work,report.verification.work,err)&&scored&&work.take(0);
}
bool rs_part_family::materialize_disjoint(display_finish finish,const rs_part_family& second,const rs_part_pair_choice (&choices)[2],
    rs_fold& destination,const load_options& output,memory_budget& query,rs_context_limits limits,
    pair_display& report,error& err) const noexcept {
  const rs_part_family* families[]{this,&second};
  return materialize_disjoint_product(finish,families,choices,destination,output,query,limits,report,err);
}
bool rs_part_family::materialize_disjoint_display(const rs_part_family& second,const rs_part_pair_choice (&choices)[2],
    rs_fold& destination,const load_options& output,memory_budget& query,rs_context_limits limits,
    rs_part_pair_display_metrics& report,error& err) const noexcept {
  return materialize_disjoint_selected(display_finish::owned_verified,second,choices,destination,output,query,limits,report,err);
}
bool rs_part_family::materialize_disjoint_selected(display_finish finish,const rs_part_family& second,const rs_part_pair_choice (&choices)[2],
    rs_fold& destination,const load_options& output,memory_budget& query,rs_context_limits limits,
    rs_part_pair_display_metrics& report,error& err) const noexcept {
  report={};
  if(destination.attempted_){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS part pair display output initialized twice");}
  meter work{limits,report.work,report.cancelled,err};const rs_part_family* families[]{this,&second};
  const bool completed=[&]() noexcept {
    if(!work.take(0))return false;
    if(!usable()||!second.usable())return fail(err,errc::invalid_graph,0,"RS part pair display family is unavailable");
    const auto* carrier=data_->source(0,err);const auto* other=second.data_->source(0,err);if(!carrier||!other)return false;
    if(!carrier->shares_backing(*other))return fail(err,errc::unsupported,0,"RS part pair display needs the same original carrier");
    if(!output.memory||output.memory==&query||output.root_boundary.storage||output.root_boundary.genome.id||output.root_boundary.genome.count)
      return fail(err,errc::invalid_graph,0,"RS part pair display needs private output/query and original reference UA");
    if(!limits.tile_classes||carrier->observations().class_count()>limits.max_classes||carrier->node_count()>output.max_nodes||carrier->node_count()-1>output.max_edges)
      return fail(err,errc::resource_limit,0,"RS part pair display complete domain exceeds limits");
    for(unsigned side=0;side<2;++side){
      const auto* family=families[side];const auto& choice=choices[side];
      if(output.memory==family->data_->memory||&query==family->data_->memory)
        return fail(err,errc::invalid_graph,side,"RS part pair display aliases family storage");
      const auto guard=[&](const rs_fold& source) noexcept {
        return output.memory!=source.storage_->memory_&& &query!=source.storage_->memory_&&
          output.memory!=source.storage_->observation_owner_->memory_&& &query!=source.storage_->observation_owner_->memory_;
      };
      if(!work.take())return false;
      if(!guard(*carrier))return fail(err,errc::invalid_graph,side,"RS part pair display aliases source storage");
      for(const auto* pin:family->data_->pins){if(!work.take())return false;
        if(!guard(*pin))return fail(err,errc::invalid_graph,side,"RS part pair display aliases donor storage");}
      const auto* part=family->data_->partition(choice.partition);uint64_t ordinal{};
      if(!part||choice.left>=part->options[0].size()||choice.right>=part->options[1].size()||
         !checked_mul(choice.left,part->options[1].size(),ordinal)||!checked_add(ordinal,choice.right,ordinal)||
         !checked_add(ordinal,part->metrics.derivation_offset,ordinal)||ordinal!=choice.derivation)
        return fail(err,errc::invalid_graph,side,"RS part pair display choice differs from original ordinal");
      const auto cut=family->data_->metrics.anchor_cut;uint64_t child[2]{};
      if(cut==carrier->root())return fail(err,errc::unsupported,side,"RS part pair display requires proper anchors");
      if(!children(*carrier,cut,child,work))return false;
    }
    auto a=carrier->begin_clade(data_->metrics.anchor_cut),b=carrier->begin_clade(second.data_->metrics.anchor_cut);uint64_t left{},right{};
    bool has_a=carrier->next_clade(a,left),has_b=carrier->next_clade(b,right);
    while(has_a&&has_b){if(!work.take())return false;
      if(left==right)return fail(err,errc::unsupported,left,"RS part pair display anchors overlap");
      if(left<right)has_a=carrier->next_clade(a,left);else has_b=carrier->next_clade(b,right);}
    pair_display emitted{};auto remaining=limits;remaining.work.max_work-=report.work;
    const bool valid=materialize_disjoint(finish,second,choices,destination,output,query,remaining,emitted,err);
    const auto prefix=report.work;report=emitted;
    return add(report.work,prefix,err)&&valid&&work.take(0);
  }();
  report.status=completed?rs_status::complete:part_failure(err);report.completed=completed;report.verified=completed&&finish==display_finish::owned_verified;
  if(!completed){destination.attempted_=true;rs_fold::release_backing(destination.storage_);destination.storage_=nullptr;
    report.verification.completed=false;report.verification.score=report.verification.ua_score=0;
    if(report.verification.prepared)report.verification.status=report.status;}
  return completed;
}
bool rs_part_family::materialize_disjoint_display(const rs_part_family& second,const rs_part_family& third,
    const rs_part_pair_choice (&choices)[3],
    rs_fold& destination,const load_options& output,memory_budget& query,rs_context_limits limits,
    rs_part_pair_display_metrics& report,error& err) const noexcept {
  report={};
  if(destination.attempted_){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS part triple display output initialized twice");}
  meter work{limits,report.work,report.cancelled,err};const rs_part_family* families[]{this,&second,&third};
  const bool completed=[&]() noexcept {
    if(!work.take(0))return false;
    if(!usable()||!second.usable()||!third.usable())return fail(err,errc::invalid_graph,0,"RS part triple display family is unavailable");
    const auto* carrier=data_->source(0,err);if(!carrier)return false;
    for(unsigned side=1;side<3;++side){const auto* other=families[side]->data_->source(0,err);if(!other)return false;
      if(!carrier->shares_backing(*other))return fail(err,errc::unsupported,side,"RS part triple display needs the same original carrier");}
    if(!output.memory||output.memory==&query||output.root_boundary.storage||output.root_boundary.genome.id||output.root_boundary.genome.count)
      return fail(err,errc::invalid_graph,0,"RS part triple display needs private output/query and original reference UA");
    if(!limits.tile_classes||carrier->observations().class_count()>limits.max_classes||carrier->node_count()>output.max_nodes||carrier->node_count()-1>output.max_edges)
      return fail(err,errc::resource_limit,0,"RS part triple display complete domain exceeds limits");
    for(unsigned side=0;side<3;++side){
      const auto* family=families[side];const auto& choice=choices[side];
      if(output.memory==family->data_->memory||&query==family->data_->memory)
        return fail(err,errc::invalid_graph,side,"RS part triple display aliases family storage");
      const auto guard=[&](const rs_fold& source) noexcept {
        return output.memory!=source.storage_->memory_&& &query!=source.storage_->memory_&&
          output.memory!=source.storage_->observation_owner_->memory_&& &query!=source.storage_->observation_owner_->memory_;
      };
      if(!work.take())return false;
      if(!guard(*carrier))return fail(err,errc::invalid_graph,side,"RS part triple display aliases source storage");
      for(const auto* pin:family->data_->pins){if(!work.take())return false;
        if(!guard(*pin))return fail(err,errc::invalid_graph,side,"RS part triple display aliases donor storage");}
      const auto* part=family->data_->partition(choice.partition);uint64_t ordinal{};
      if(!part||choice.left>=part->options[0].size()||choice.right>=part->options[1].size()||
         !checked_mul(choice.left,part->options[1].size(),ordinal)||!checked_add(ordinal,choice.right,ordinal)||
         !checked_add(ordinal,part->metrics.derivation_offset,ordinal)||ordinal!=choice.derivation)
        return fail(err,errc::invalid_graph,side,"RS part triple display choice differs from original ordinal");
      const auto cut=family->data_->metrics.anchor_cut;uint64_t child[2]{};
      if(cut==carrier->root())return fail(err,errc::unsupported,side,"RS part triple display requires proper anchors");
      if(!children(*carrier,cut,child,work))return false;
    }
    for(unsigned i=0;i<3;++i)for(unsigned j=i+1;j<3;++j){
      auto a=carrier->begin_clade(families[i]->data_->metrics.anchor_cut),b=carrier->begin_clade(families[j]->data_->metrics.anchor_cut);
      uint64_t left{},right{};bool has_a=carrier->next_clade(a,left),has_b=carrier->next_clade(b,right);
      while(has_a&&has_b){if(!work.take())return false;
        if(left==right)return fail(err,errc::unsupported,left,"RS part triple display anchors overlap");
        if(left<right)has_a=carrier->next_clade(a,left);else has_b=carrier->next_clade(b,right);}
    }
    pair_display emitted{};auto remaining=limits;remaining.work.max_work-=report.work;
    const bool valid=materialize_disjoint_product(display_finish::owned_verified,families,choices,destination,output,query,remaining,emitted,err);
    const auto prefix=report.work;report=emitted;
    return add(report.work,prefix,err)&&valid&&work.take(0);
  }();
  report.status=completed?rs_status::complete:part_failure(err);report.completed=report.verified=completed;
  if(!completed){destination.attempted_=true;rs_fold::release_backing(destination.storage_);destination.storage_=nullptr;
    report.verification.completed=false;report.verification.score=report.verification.ua_score=0;
    if(report.verification.prepared)report.verification.status=report.status;}
  return completed;
}
template<unsigned Count,class Report>
bool rs_part_family::optimize_disjoint_product(const rs_part_family* const (&families)[Count],rs_fold& destination,
    const load_options& output,memory_budget& query,rs_context_limits limits,uint64_t max_derivations,
    Report& report,error& err) const noexcept {
  static_assert(Count==2||Count==3);
  report={};
  if(destination.attempted_){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,Count==2?"RS part pair output initialized twice":"RS part triple output initialized twice");}
  meter work{limits,report.work,report.cancelled,err};
  uint64_t upper{},upper_ua{};
  const bool completed=[&]() noexcept {
    if(!work.take(0))return false;
    if(!usable()||!families[1]->usable())return fail(err,errc::invalid_graph,0,Count==2?"RS part pair family is unavailable":"RS part triple family is unavailable");
    const auto* carrier=data_->source(0,err);const auto* other=families[1]->data_->source(0,err);if(!carrier||!other)return false;
    if(!carrier->shares_backing(*other))return fail(err,errc::unsupported,0,Count==2?"RS part pair needs the same immutable carrier":"RS part triple needs the same immutable carrier");
    if constexpr(Count==3){
      if(!families[2]->usable())return fail(err,errc::invalid_graph,0,"RS part triple family is unavailable");
      const auto* third=families[2]->data_->source(0,err);if(!third)return false;
      if(!carrier->shares_backing(*third))return fail(err,errc::unsupported,0,"RS part triple needs the same immutable carrier");
    }
    if(!output.memory||output.memory==&query||output.root_boundary.storage||output.root_boundary.genome.id||output.root_boundary.genome.count)
      return fail(err,errc::invalid_graph,0,Count==2?"RS part pair needs private output/query budgets and original reference UA":"RS part triple needs private output/query budgets and original reference UA");
    for(unsigned side=0;side<Count;++side){
      const auto* family=families[side];
      if(output.memory==family->data_->memory||&query==family->data_->memory)
        return fail(err,errc::invalid_graph,side,Count==2?"RS part pair aliases family storage":"RS part triple aliases family storage");
      const auto guard=[&](const rs_fold& source) noexcept {
        return output.memory!=source.storage_->memory_&& &query!=source.storage_->memory_&&
          output.memory!=source.storage_->observation_owner_->memory_&& &query!=source.storage_->observation_owner_->memory_;
      };
      if(!guard(*carrier))return fail(err,errc::invalid_graph,side,Count==2?"RS part pair aliases source storage":"RS part triple aliases source storage");
      for(const auto* pin:family->data_->pins)if(!guard(*pin))return fail(err,errc::invalid_graph,side,Count==2?"RS part pair aliases donor storage":"RS part triple aliases donor storage");
      report.anchor_cut[side]=family->data_->metrics.anchor_cut;
      report.side_derivations[side]=family->data_->metrics.derivations;report.partition_count[side]=family->data_->partition_count;
      const auto* cut=carrier->node(report.anchor_cut[side]);uint64_t child[2]{};
      if(!cut||report.anchor_cut[side]==carrier->root())
        return fail(err,errc::unsupported,side,Count==2?"RS part pair needs proper binary anchors":"RS part triple needs proper binary anchors");
      if(!children(*carrier,report.anchor_cut[side],child,work))return false;
    }
    for(unsigned i=0;i<Count;++i)for(unsigned j=i+1;j<Count;++j){
      auto a=carrier->begin_clade(report.anchor_cut[i]),b=carrier->begin_clade(report.anchor_cut[j]);uint64_t left{},right{};
      bool has_left=carrier->next_clade(a,left),has_right=carrier->next_clade(b,right);
      while(has_left&&has_right){
        if(!work.take())return false;
        if(left==right)return fail(err,errc::unsupported,left,Count==2?
          "RS part pair anchors must be disjoint":"RS part triple anchors must be pairwise disjoint");
        if(left<right)has_left=carrier->next_clade(a,left);else has_right=carrier->next_clade(b,right);
      }
    }
    const rs_part_family_limits ceilings{};
    if constexpr(Count==2){
      if(!max_derivations||max_derivations>ceilings.max_derivations||!report.side_derivations[0]||!report.side_derivations[1]||
         !checked_mul(report.side_derivations[0],report.side_derivations[1],report.derivations)||report.derivations>max_derivations)
        return fail(err,errc::resource_limit,0,Count==2?"RS part pair derivation product exceeds limit":"RS part triple derivation product exceeds limit");
    }else{
      uint64_t ab{};
      if(!max_derivations||max_derivations>ceilings.max_derivations||!report.side_derivations[0]||!report.side_derivations[1]||!report.side_derivations[2]||
         !checked_mul(report.side_derivations[0],report.side_derivations[1],ab)||
         !checked_mul(ab,report.side_derivations[2],report.derivations)||report.derivations>max_derivations)
        return fail(err,errc::resource_limit,0,"RS part triple derivation product exceeds limit");
    }
    report.classes=carrier->observations().class_count();report.sites=carrier->observations().site_count();report.logical_leaves=carrier->observations().leaf_count();
    if(!limits.tile_classes||report.classes>limits.max_classes||carrier->node_count()>output.max_nodes||carrier->node_count()-1>output.max_edges)
      return fail(err,errc::resource_limit,0,Count==2?"RS part pair complete domain exceeds output or class limits":"RS part triple complete domain exceeds output or class limits");
    report.output_baseline_bytes=output.memory->current();
    const bool scored=carrier->score({limits.work.max_work-report.work},report.identity_verification,err,&query);
    report.identity_work=report.identity_verification.work;
    if(!add(report.work,report.identity_work,err)||!scored||!work.take(0))return false;
    for(const auto* family:families)if(!family->data_->metrics.seed_verified||
       family->data_->metrics.seed_score!=report.identity_verification.score||family->data_->metrics.seed_ua_score!=report.identity_verification.ua_score)
      return fail(err,errc::invalid_graph,0,Count==2?"RS part pair seed differs from verified families":"RS part triple seed differs from verified families");
    report.identity_verifications=report.candidates_scored=1;report.prepared=true;
    upper=report.baseline_total=report.identity_verification.score;upper_ua=report.identity_verification.ua_score;report.selected_derivation=0;
    const auto resolve=[&](unsigned side,uint64_t ordinal,rs_part_pair_choice& out) noexcept {
      const auto* family=families[side];
      for(uint64_t p=0;p<family->data_->partition_count;++p){
        if(!work.take())return false;
        const auto& row=family->data_->partition(p)->metrics;
        if(ordinal>=row.derivation_offset&&ordinal-row.derivation_offset<row.derivations){
          const auto local=ordinal-row.derivation_offset;out={p,local/row.slot_options[1],local%row.slot_options[1],ordinal};return true;
        }
      }
      return fail(err,errc::invalid_graph,ordinal,Count==2?"RS part pair ordinal is unavailable":"RS part triple ordinal is unavailable");
    };
    const auto account=[&](pair_display const& displayed,uint64_t& phase) noexcept {
      report.cancelled=report.cancelled||displayed.cancelled;
      return add(report.work,displayed.work,err)&&add(phase,displayed.work,err)&&
        add(report.materialized_nodes,displayed.materialized_nodes,err)&&
        add(report.materialized_clade_members,displayed.materialized_clade_members,err)&&add(report.topology_copy_bytes,displayed.topology_copy_bytes,err);
    };
    for(uint64_t ordinal=1;ordinal<report.derivations;++ordinal){
      if(!work.take())return false;
      rs_part_pair_choice choice[Count]{};
      if constexpr(Count==2){
        if(!resolve(0,ordinal/report.side_derivations[1],choice[0])||!resolve(1,ordinal%report.side_derivations[1],choice[1]))return false;
      }else{
        const auto prefix=ordinal/report.side_derivations[2];
        if(!resolve(0,prefix/report.side_derivations[1],choice[0])||!resolve(1,prefix%report.side_derivations[1],choice[1])||
           !resolve(2,ordinal%report.side_derivations[2],choice[2]))return false;
      }
      bool verified{};
      {rs_fold temporary{};pair_display displayed{};auto remaining=limits;remaining.work.max_work-=report.work;
        const bool emitted=materialize_disjoint_product(display_finish::owned_verified,families,choice,temporary,output,query,remaining,displayed,err);
        if(!account(displayed,report.candidate_work))return false;
        if(emitted){verified=true;++report.candidates_scored;
          if(displayed.verification.score<upper){upper=displayed.verification.score;upper_ua=displayed.verification.ua_score;
            for(unsigned side=0;side<Count;++side)report.selected[side]=choice[side];
            report.selected_derivation=ordinal;++report.incumbents_verified;}}
      }
      if(output.memory->current()!=report.output_baseline_bytes)return fail(err,errc::invalid_graph,ordinal,Count==2?"RS part pair temporary output did not retire":"RS part triple temporary output did not retire");
      ++report.temporary_restorations;if(!verified||!work.take(0))return false;
    }
    pair_display final{};auto remaining=limits;remaining.work.max_work-=report.work;
    const bool emitted=materialize_disjoint_product(display_finish::owned_verified,families,report.selected,destination,output,query,remaining,final,err);
    report.verification=final.verification;
    if(!account(final,report.final_work)||!emitted||!work.take(0))return false;
    if(report.verification.score!=upper||report.verification.ua_score!=upper_ua)
      return fail(err,errc::invalid_graph,report.selected_derivation,Count==2?"RS part pair final TOTAL/UA differs":"RS part triple final TOTAL/UA differs");
    for(unsigned side=0;side<Count;++side)report.selected_row[side]=families[side]->data_->partition(report.selected[side].partition)->metrics;
    report.score=upper;report.ua_score=upper_ua;report.selected_identity=!report.selected_derivation;report.improved=upper<report.baseline_total;return true;
  }();
  report.status=completed?rs_status::complete:part_failure(err);report.completed=report.optimal=report.verified=completed;
  if(!completed){destination.attempted_=true;rs_fold::release_backing(destination.storage_);destination.storage_=nullptr;
    report.baseline_total=report.score=report.ua_score=0;report.selected_derivation=none;
    for(unsigned side=0;side<Count;++side){report.selected[side]={};report.selected_row[side]={};}
    report.selected_identity=report.improved=false;report.identity_verification.completed=report.verification.completed=false;
    report.identity_verification.score=report.identity_verification.ua_score=report.verification.score=report.verification.ua_score=0;
    if(report.identity_verification.prepared)report.identity_verification.status=report.status;
    if(report.verification.prepared)report.verification.status=report.status;
  }
  return completed;
}
bool rs_part_family::optimize_disjoint_global_bnb(const rs_part_family& second,const rs_part_family& third,
    const rs_fold* const* sources,size_t source_count,uint64_t c_leaves,byte_view c_descendant,bool partitioned,
    rs_fold& destination,const load_options& output,const load_options& working,memory_budget& family,
    memory_budget& query,rs_part_family_limits options,rs_part_triple_metrics& report,
    rs_part_triple_global_metrics& phases,error& err) const noexcept {
  return optimize_disjoint_global_selected(global_origins::verified_families,second,third,sources,source_count,
    c_leaves,c_descendant,partitioned,destination,output,working,family,query,options,report,phases,err);
}
bool rs_part_family::prepare_and_optimize_disjoint_global_bnb(uint64_t b_cut,uint64_t c_cut,
    const rs_fold* const* sources,size_t source_count,uint64_t c_leaves,byte_view c_descendant,bool partitioned,
    rs_fold& destination,const load_options& output,const load_options& working,memory_budget& family,
    memory_budget& query,rs_part_family_limits options,rs_part_family_metrics& b_preparation,
    rs_part_family_metrics& c_preparation,rs_part_triple_metrics& report,rs_part_triple_global_metrics& phases,error& err) const noexcept {
  b_preparation={};c_preparation={};report={};phases={};
  if(destination.attempted_){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS global triple output initialized twice");}
  const bool completed=[&]() noexcept {
    if(!usable())return fail(err,errc::invalid_graph,0,"RS global preparation needs a ready original family");
    const auto* original=data_->source(0,err);if(!original)return false;
    rs_part_family second{},third{};uint64_t preparation_work{};
    rs_context b_context{},c_context{};rs_context_metrics paired[2]{};
    const bool contexts=b_context.initialize_pair_selected(c_context,*original,b_cut,c_cut,family,query,options.kernel,paired[0],paired[1],err);
    rs_part_family_metrics* preparations[]{&b_preparation,&c_preparation};
    for(unsigned side=0;side<2;++side){
      auto& next=*preparations[side];const auto& context=paired[side];
      next.anchor_cut=context.cut;next.classes=context.classes;next.sites=context.sites;next.logical_leaves=context.logical_leaves;
      next.part_leaves=context.part_leaves;next.context=context;next.context_work=next.work=context.work;
      next.cancelled=context.cancelled;next.status=context.status;
    }
    if(!contexts)return false;
    auto remaining=options;remaining.kernel.work.max_work-=paired[1].work;
    const bool built_b=second.initialize_selected(*original,b_cut,sources,source_count,family,query,remaining,
      b_preparation,partitioned,seed_policy::immediate_search,err,nullptr,nullptr,nullptr,&b_context);
    if(!add(preparation_work,b_preparation.work,err)||!built_b)return false;
    remaining=options;remaining.kernel.work.max_work-=preparation_work;
    const bool built_c=third.initialize_selected(*original,c_cut,sources,source_count,family,query,remaining,
      c_preparation,partitioned,seed_policy::immediate_search,err,nullptr,nullptr,nullptr,&c_context);
    if(!add(preparation_work,c_preparation.work,err)||!built_c)return false;
    remaining.kernel.work.max_work=options.kernel.work.max_work-preparation_work;
    // The only route to pending original owners is this synchronous operation.
    // Its current whole witness, not a preparation scalar, activates both.
    const bool optimized=optimize_disjoint_global_selected(global_origins::owned_pending,second,third,sources,source_count,
      c_leaves,c_descendant,partitioned,destination,output,working,family,query,remaining,report,phases,err);
    if(!optimized)return false;
    if(options.kernel.cancellation.stop_requested()){
      report.cancelled=true;
      return fail(err,errc::resource_limit,report.work,"RS owned global preparation cancelled before return");
    }
    return true;
  }();
  report.cancelled=report.cancelled||b_preparation.cancelled||c_preparation.cancelled;
  if(!completed){
    if(!b_preparation.prepared)b_preparation.status=part_failure(err);
    if(!c_preparation.prepared)c_preparation.status=part_failure(err);
    destination.attempted_=true;rs_fold::release_backing(destination.storage_);destination.storage_=nullptr;
    report.status=part_failure(err);report.cancelled=report.cancelled||options.kernel.cancellation.stop_requested();
    report.completed=report.optimal=report.verified=report.selected_identity=report.improved=false;
    report.baseline_total=report.score=report.ua_score=0;report.selected_derivation=none;
    for(unsigned side=0;side<3;++side){report.selected[side]={};report.selected_row[side]={};}
    report.identity_verification.completed=report.verification.completed=false;
    report.identity_verification.score=report.identity_verification.ua_score=report.verification.score=report.verification.ua_score=0;
    if(report.identity_verification.prepared)report.identity_verification.status=report.status;
    if(report.verification.prepared)report.verification.status=report.status;
  }
  return completed;
}
bool rs_part_family::optimize_disjoint_global_selected(global_origins origins,const rs_part_family& second,const rs_part_family& third,
    const rs_fold* const* sources,size_t source_count,uint64_t c_leaves,byte_view c_descendant,bool partitioned,
    rs_fold& destination,const load_options& output,const load_options& working,memory_budget& family,
    memory_budget& query,rs_part_family_limits options,rs_part_triple_metrics& report,
    rs_part_triple_global_metrics& phases,error& err) const noexcept {
  report={};phases={};
  if(destination.attempted_){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS global triple output initialized twice");}
  const auto& limits=options.kernel;meter work{limits,report.work,report.cancelled,err};
  const rs_part_family* const families[]{this,&second,&third};uint64_t upper{},upper_ua{};
  active_profile profile{query};uint64_t active_group=none;
  active_profile b_profile{query};
  const auto profile_control=[&](uint64_t amount) noexcept {
    const auto before=report.work;const bool taken=work.take(amount);
    return add(profile.work,report.work-before,err)&&taken;
  };
  const auto retire_profile=[&]() noexcept {
    if(!profile.populated())return true;
    const bool billed=profile_control(1);const bool retired=profile.retire(err);
    return billed&&retired;
  };
  const auto b_profile_control=[&](uint64_t amount) noexcept {
    const auto before=report.work;const bool taken=work.take(amount);
    return add(b_profile.work,report.work-before,err)&&taken;
  };
  const auto retire_b_profile=[&]() noexcept {
    if(!b_profile.populated())return true;
    const bool billed=b_profile_control(1);const bool retired=b_profile.retire(err);
    return billed&&retired;
  };
  const auto charge=[&](uint64_t amount,uint64_t& phase) noexcept {return add(report.work,amount,err)&&add(phase,amount,err);};
  const auto remaining=[&]() noexcept {auto next=limits;next.work.max_work-=report.work;return next;};
  const auto emission=[&](const pair_display& emitted,uint64_t& phase) noexcept {
    report.cancelled=report.cancelled||emitted.cancelled;
    return charge(emitted.work,phase)&&add(report.materialized_nodes,emitted.materialized_nodes,err)&&
      add(report.materialized_clade_members,emitted.materialized_clade_members,err)&&add(report.topology_copy_bytes,emitted.topology_copy_bytes,err);
  };
  bool completed=[&]() noexcept {
    if(!work.take(0))return false;
    if(origins==global_origins::verified_families){
      for(const auto* f:families)if(!f->usable())return fail(err,errc::invalid_graph,0,"RS global triple needs ready original families");
    }else{
      if(!usable())return fail(err,errc::invalid_graph,0,"RS global preparation needs a ready original family");
      for(unsigned side=1;side<3;++side){const auto* f=families[side];
        if(!f->data_||f->data_->ready||!f->data_->metrics.prepared||f->data_->metrics.seed_verified)
          return fail(err,errc::invalid_graph,side,"RS global preparation needs private pending originals");
      }
    }
    const auto* carrier=data_->source(0,err);if(!carrier)return false;
    if(!output.memory||!working.memory||output.memory==working.memory||output.memory==&family||output.memory==&query||
       working.memory==&family||working.memory==&query||&family==&query||
       output.root_boundary.storage||output.root_boundary.genome.id||output.root_boundary.genome.count||
       working.root_boundary.storage||working.root_boundary.genome.id||working.root_boundary.genome.count)
      return fail(err,errc::invalid_graph,0,"RS global triple needs distinct working/output/family/query budgets and original UA");
    const auto guard=[&](const rs_fold& source) noexcept {
      if(!work.take())return false;
      if(!source.fixed_storage())return fail(err,errc::unsupported,0,"RS global triple source must be ready and fixed");
      memory_budget* budgets[]{output.memory,working.memory,&query,&family};
      for(auto* budget:budgets)
        if(budget==source.storage_->memory_||budget==source.storage_->observation_owner_->memory_)
          return fail(err,errc::invalid_graph,0,"RS global triple aliases original source storage");
      return true;
    };
    for(unsigned side=0;side<3;++side){
      const auto* f=families[side];const auto* original=f->data_->source(0,err);if(!original)return false;
      if(!carrier->shares_backing(*original))return fail(err,errc::unsupported,side,"RS global triple needs the same immutable carrier");
      if(output.memory==f->data_->memory||working.memory==f->data_->memory||&query==f->data_->memory)
        return fail(err,errc::invalid_graph,side,"RS global triple aliases original family storage");
      if(!guard(*original))return false;
      for(const auto* pin:f->data_->pins)if(!guard(*pin))return false;
      report.anchor_cut[side]=f->data_->metrics.anchor_cut;report.side_derivations[side]=f->data_->metrics.derivations;
      report.partition_count[side]=f->data_->partition_count;uint64_t child[2]{};
      if(report.anchor_cut[side]==carrier->root())return fail(err,errc::unsupported,side,"RS global triple needs proper binary anchors");
      if(!children(*carrier,report.anchor_cut[side],child,work))return false;
      for(unsigned slot=0;slot<2;++slot){if(!work.take())return false;
        const auto* p=f->data_->partition(0);if(!p||p->options[slot].empty())return fail(err,errc::invalid_graph,side,"RS global triple original child is absent");
        const auto option=p->options[slot][0];const auto* source=f->data_->source(option.source,err);
        if(!source||!source->shares_backing(*carrier)||option.node!=child[slot])
          return fail(err,errc::invalid_graph,side,"RS global triple original child differs");
      }
    }
    for(unsigned i=0;i<3;++i)for(unsigned j=i+1;j<3;++j){
      auto a=carrier->begin_clade(report.anchor_cut[i]),b=carrier->begin_clade(report.anchor_cut[j]);uint64_t av{},bv{};
      bool ha=carrier->next_clade(a,av),hb=carrier->next_clade(b,bv);
      while(ha&&hb){if(!work.take())return false;
        if(av==bv)return fail(err,errc::unsupported,av,"RS global triple anchors must be pairwise disjoint");
        if(av<bv)ha=carrier->next_clade(a,av);else hb=carrier->next_clade(b,bv);}
    }
    const rs_part_family_limits ceilings{};
    if((source_count&&!sources)||source_count>options.max_sources||options.max_sources>ceilings.max_sources||
       !options.max_options||options.max_options>ceilings.max_options)
      return fail(err,errc::resource_limit,source_count,"RS global triple source/option cap exceeds limit");
    for(size_t i=0;i<source_count;++i){
      if(!sources[i])return fail(err,errc::invalid_graph,i,"RS global triple donor is null");
      if(!guard(*sources[i]))return false;
    }
    for(const auto* f:families)for(uint64_t p=0;p<f->data_->partition_count;++p){
      if(!work.take())return false;
      const auto& row=f->data_->partition(p)->metrics;
      if(row.slot_options[0]>options.max_options||row.slot_options[1]>options.max_options)
        return fail(err,errc::resource_limit,p,"RS global triple original option cap exceeds limit");
    }
    uint64_t prefixes{};
    if(!options.max_derivations||options.max_derivations>ceilings.max_derivations||!report.side_derivations[0]||!report.side_derivations[1]||!report.side_derivations[2]||
       !checked_mul(report.side_derivations[0],report.side_derivations[1],prefixes)||
       !checked_mul(prefixes,report.side_derivations[2],report.derivations)||report.derivations>options.max_derivations)
      return fail(err,errc::resource_limit,0,"RS global triple derivation product exceeds limit");
    report.classes=carrier->observations().class_count();report.sites=carrier->observations().site_count();report.logical_leaves=carrier->observations().leaf_count();
    if(!limits.tile_classes||report.classes>limits.max_classes||carrier->node_count()>output.max_nodes||carrier->node_count()-1>output.max_edges)
      return fail(err,errc::resource_limit,0,"RS global triple complete domain exceeds limits");
    report.output_baseline_bytes=output.memory->current();const auto working_baseline=working.memory->current();
    // This freshly scored and pinned whole carrier, not a context/preparation
    // scalar, owns the initial global upper bound for this synchronous query.
    rs_fold incumbent{};
    const bool seeded=carrier->score({limits.work.max_work-report.work},report.identity_verification,err,&query);
    report.identity_work=report.identity_verification.work;
    if(!add(report.work,report.identity_work,err)||!seeded||!work.take(0))return false;
    if(origins==global_origins::verified_families){
      for(const auto* f:families)if(!f->data_->metrics.seed_verified||f->data_->metrics.seed_score!=report.identity_verification.score||
         f->data_->metrics.seed_ua_score!=report.identity_verification.ua_score)
        return fail(err,errc::invalid_graph,0,"RS global triple seed differs from original families");
    }else{
      if(!data_->metrics.seed_verified||data_->metrics.seed_score!=report.identity_verification.score||
         data_->metrics.seed_ua_score!=report.identity_verification.ua_score)
        return fail(err,errc::invalid_graph,0,"RS global triple seed differs from original families");
      for(unsigned side=1;side<3;++side){
        if(!work.take())return false;
        const auto& context=families[side]->data_->metrics.context;
        if(!context.prepared||context.classes!=report.classes||context.classes_completed!=report.classes||
           context.identity_total!=report.identity_verification.score||context.baseline_total!=report.identity_verification.score||
           context.baseline_ua!=report.identity_verification.ua_score)
          return fail(err,errc::invalid_graph,side,"RS global original context differs from NEW whole TOTAL/UA");
      }
      if(!work.take(0))return false;
      // The genuine current query whole verifies these SAME-carrier originals.
      // Earlier preparation snapshots remain unseeded: no duplicate whole call
      // or work is claimed. Hidden owners retire before the owning entry returns.
      for(unsigned side=1;side<3;++side){auto* hidden=families[side]->data_.get();
        hidden->metrics.seed_score=report.identity_verification.score;
        hidden->metrics.seed_ua_score=report.identity_verification.ua_score;
        hidden->metrics.seed_verified=true;hidden->ready=true;
      }
      if(!work.take(0))return false;
    }
    if(!incumbent.share_from(*carrier,err))return false;
    upper=report.baseline_total=report.identity_verification.score;upper_ua=report.identity_verification.ua_score;
    report.identity_verifications=report.candidates_scored=1;report.selected_derivation=0;report.prepared=true;
    const auto resolve=[&](unsigned axis,uint64_t ordinal,rs_part_pair_choice& choice) noexcept {
      for(uint64_t p=0;p<families[axis]->data_->partition_count;++p){if(!work.take())return false;
        const auto& row=families[axis]->data_->partition(p)->metrics;
        if(ordinal>=row.derivation_offset&&ordinal-row.derivation_offset<row.derivations){const auto local=ordinal-row.derivation_offset;
          choice={p,local/row.slot_options[1],local%row.slot_options[1],ordinal};return true;}}
      return fail(err,errc::invalid_graph,ordinal,"RS global triple original ordinal is unavailable");
    };
    for(uint64_t ordinal=0;ordinal<prefixes;++ordinal){
      if(!work.take()||!add(phases.prefixes_started,1,err))return false;
      rs_part_pair_choice ab[2]{};
      if(!resolve(0,ordinal/report.side_derivations[1],ab[0])||!resolve(1,ordinal%report.side_derivations[1],ab[1]))return false;
      if(origins==global_origins::owned_pending){
        if(!profile_control(1))return false;
        if(active_group!=ab[0].derivation){
          if(!retire_profile())return false;
          active_group=ab[0].derivation;
        }
      }
      const bool original=ordinal==0&&ab[0].derivation==0&&ab[1].derivation==0&&ab[0].partition==0&&ab[0].left==0&&ab[0].right==0&&
        ab[1].partition==0&&ab[1].left==0&&ab[1].right==0;
      const bool prefix_completed=[&]() noexcept {
        rs_fold prefix{};rs_part_family local{};const rs_part_family* current=&third;const rs_fold* anchor=carrier;
        if(!original){
          pair_display emitted{};
          const bool built=materialize_disjoint_selected(display_finish::immediate_selection,second,ab,prefix,working,query,remaining(),emitted,err);
          if(!emission(emitted,phases.ab_work)||!add(phases.ab_verification_work,emitted.verification.work,err)||!built)return false;
          if(!add(phases.ab_materializations,1,err))return false;
          anchor=&prefix;
        }else if(!add(phases.original_ab_reuses,1,err))return false;
        uint64_t cut=none,selector_work{};bool selector_cancelled{};
        const auto selector_limits=remaining();meter selector{selector_limits,selector_work,selector_cancelled,err};
        const bool selected=select_named_part(*anchor,c_leaves,c_descendant,cut,selector);
        report.cancelled=report.cancelled||selector_cancelled;
        if(!charge(selector_work,phases.c_selector_work)||!selected)return false;
        if(original){if(cut!=report.anchor_cut[2])return fail(err,errc::invalid_graph,cut,"RS global triple original C selector differs");}
        else{
          const rs_context* auxiliary_inside=nullptr;
          if(origins==global_origins::owned_pending){
            if(!work.take())return false;
            if(ab[1].derivation==0&&ab[1].partition==0&&ab[1].left==0&&ab[1].right==0){
              uint64_t original_children[2]{};
              if(!children(*carrier,report.anchor_cut[1],original_children,work)||!work.take())return false;
              const auto* row=second.data_->partition(0);
              if(!row)return fail(err,errc::invalid_graph,0,"RS auxiliary B original row is unavailable");
              for(unsigned side=0;side<2;++side){
                if(!work.take())return false;
                if(row->options[side].empty()||row->options[side][0].source!=0||row->options[side][0].node!=original_children[side])
                  return fail(err,errc::invalid_graph,side,"RS auxiliary B tuple is not the original source children");
              }
              auxiliary_inside=&second.data_->context;
            }else{
              if(!work.take())return false;
              if(ab[0].derivation==0&&ab[0].partition==0&&ab[0].left==0&&ab[0].right==0){
                uint64_t original_children[2]{};
                if(!children(*carrier,report.anchor_cut[0],original_children,work)||!work.take())return false;
                const auto* row=data_->partition(0);
                if(!row)return fail(err,errc::invalid_graph,0,"RS auxiliary A original row is unavailable");
                for(unsigned side=0;side<2;++side){
                  if(!work.take())return false;
                  if(row->options[side].empty()||row->options[side][0].source!=0||row->options[side][0].node!=original_children[side])
                    return fail(err,errc::invalid_graph,side,"RS auxiliary A tuple is not the original source children");
                }
                auxiliary_inside=&data_->context;
              }
            }
          }
          profile_binding binding{};active_profile* active=nullptr;auto role=profile_role::none;
          if(origins==global_origins::owned_pending&&!b_profile_control(1))return false;
          if(origins==global_origins::owned_pending&&report.side_derivations[0]>1&&report.side_derivations[1]>1&&ab[1].derivation==1){
            // A0B1 already evaluates the selected B interior. Retain only this
            // one B lane; later A groups use it as their single auxiliary.
            if(!b_profile_control(1))return false;
            const auto* row=second.data_->partition(ab[1].partition);
            if(!row)return fail(err,errc::invalid_graph,ab[1].partition,"RS first B profile row is absent");
            binding.family=&second;binding.original=carrier;binding.cut=report.anchor_cut[1];binding.group=ab[1].derivation;
            binding.partition=ab[1].partition;binding.choices[0]=ab[1].left;binding.choices[1]=ab[1].right;
            for(unsigned side=0;side<2;++side){
              if(!b_profile_control(1))return false;
              if(binding.choices[side]>=row->options[side].size())return fail(err,errc::invalid_graph,side,"RS first B profile option is absent");
              const auto option=row->options[side][size_t(binding.choices[side])];
              binding.sources[side]=second.data_->source(option.source,err);if(!binding.sources[side])return false;
              binding.nodes[side]=option.node;
            }
            active=&b_profile;role=ab[0].derivation?profile_role::replay:profile_role::capture;
          }else if(origins==global_origins::owned_pending&&ab[0].derivation&&report.side_derivations[1]>1){
            if(!profile_control(1))return false;
            const auto* row=data_->partition(ab[0].partition);
            if(!row)return fail(err,errc::invalid_graph,ab[0].partition,"RS active A group row is absent");
            binding.family=this;binding.original=carrier;binding.cut=report.anchor_cut[0];binding.group=ab[0].derivation;
            binding.partition=ab[0].partition;binding.choices[0]=ab[0].left;binding.choices[1]=ab[0].right;
            for(unsigned side=0;side<2;++side){
              if(!profile_control(1))return false;
              if(binding.choices[side]>=row->options[side].size())return fail(err,errc::invalid_graph,side,"RS active A group option is absent");
              const auto option=row->options[side][size_t(binding.choices[side])];
              binding.sources[side]=data_->source(option.source,err);if(!binding.sources[side])return false;
              binding.nodes[side]=option.node;
            }
            active=&profile;role=ab[1].derivation?profile_role::replay:profile_role::capture;
          }
          auto next=options;next.kernel=remaining();rs_part_prepare_select_metrics prepared{};
          if(!add(phases.c_rebuilds,1,err))return false;
          const bool built=prepare_corresponding(local,prefix_check::current_carrier,0,*anchor,cut,sources,source_count,third,partitioned,
            family,query,output,next,prepared,err,auxiliary_inside,active,active?&binding:nullptr,role);
          const auto& m=prepared.preparation;const auto& reused=prepared.inside_reuse;
          report.cancelled=report.cancelled||prepared.cancelled||m.cancelled;
          if(!charge(m.work,phases.c_preparation_work)||!charge(prepared.correspondence_work,phases.c_correspondence_work)||
             !add(phases.c_preparation_seed_verifications,uint64_t(m.seed_verified),err)||!add(phases.c_context_work,m.context.work,err)||
             !add(phases.c_context_binding_work,reused.binding_work,err)||!add(phases.c_context_inside_reuses,uint64_t(reused.completed),err)||
             !add(phases.c_context_reused_forms,reused.source_forms,err)||!add(phases.c_context_evaluated_forms,reused.evaluated_forms,err)||
             !add(phases.c_context_reused_classes,reused.classes_reused,err))return false;
          if(!built)return false;
          if(local.usable()||m.seed_verified||m.seed_verification.completed)
            return fail(err,errc::invalid_graph,ordinal,"RS global triple pending C acquired local seed authority");
          current=&local;
        }
        for(uint64_t p=0;p<current->data_->partition_count;++p){
          if(!work.take(uint64_t(p!=0)))return false;
          const auto* part=current->data_->partition(p);
          for(uint64_t left=0;left<part->options[0].size();++left){
            if(!work.take()||!add(phases.left_branches,1,err)||!add(phases.bounds,1,err))return false;
            rs_part_joint_metrics bounded{};bounded.classes=report.classes;uint64_t lower{};
            const bool complete=current->bound_selected(p,left,*anchor,query,remaining(),bounded,lower,err);
            report.cancelled=report.cancelled||bounded.cancelled;
            if(!charge(bounded.work,phases.bound_work)||!add(phases.bound_tiles,bounded.tiles,err)||
               !add(phases.bound_node_class_cells,bounded.node_class_cells,err)||!complete)return false;
            if(lower>=upper){
              // Only the single ORIGINAL global000 tuple has been scored.
              // C0 in every other AB prefix remains part of this rectangle.
              const auto already=uint64_t(original&&p==0&&left==0);
              if(!add(phases.pruned_prefixes,1,err)||!add(phases.covered_derivations,part->options[1].size()-already,err))return false;
              continue;
            }
            for(uint64_t right=0;right<part->options[1].size();++right){
              if(original&&p==0&&left==0&&right==0)continue;
              if(!work.take()||!add(phases.right_branches,1,err))return false;
              rs_part_display_metrics scored{};
              const bool exact=current->score_display_selected(!original,p,left,right,query,remaining(),scored,err);
              report.cancelled=report.cancelled||scored.cancelled;
              if(!charge(scored.work,phases.candidate_score_work)||!add(phases.candidate_tiles,scored.tiles,err)||
                 !add(phases.candidate_node_class_cells,scored.node_class_cells,err)||!exact||!add(report.candidates_scored,1,err))return false;
              if(scored.contextual_total>=upper)continue;
              if(!add(phases.provisional_gains,1,err))return false;
              rs_part_pair_choice choice[3]{ab[0],ab[1],{p,left,right,scored.derivation}};
              rs_part_pair_choice original_c{};if(!resolve(2,scored.derivation,original_c))return false;
              if(original_c.partition!=p||original_c.left!=left||original_c.right!=right)
                return fail(err,errc::invalid_graph,ordinal,"RS global triple current C ordinal differs");
              choice[2]=original_c;uint64_t global{};
              if(!checked_mul(ordinal,report.side_derivations[2],global)||!checked_add(global,scored.derivation,global))
                return fail(err,errc::overflow,ordinal,"RS global triple tuple overflows");
              const bool accepted=[&]() noexcept {rs_fold witness{};pair_display verified{};
                const bool emitted=materialize_disjoint_product(display_finish::owned_verified,families,choice,witness,output,query,remaining(),verified,err);
                if(!emission(verified,phases.incumbent_work)||!add(phases.incumbent_score_work,verified.verification.work,err))return false;
                uint64_t cells{};if(verified.verification.completed&&(!checked_mul(verified.verification.nodes,verified.verification.classes,cells)||
                   !add(phases.incumbent_node_class_cells,cells,err)))return false;
                if(!emitted||!work.take(0))return false;
                if(verified.verification.score!=scored.contextual_total)
                  return fail(err,errc::invalid_graph,global,"RS global triple contextual/ORIGINAL whole TOTAL differs");
                // Retain the new owned whole witness; the previous incumbent
                // retires here, with its old/new overlap charged to output.
                auto* old=incumbent.storage_;incumbent.storage_=witness.storage_;witness.storage_=old;
                upper=verified.verification.score;upper_ua=verified.verification.ua_score;
                for(unsigned side=0;side<3;++side)report.selected[side]=choice[side];
                report.selected_derivation=global;if(!add(report.incumbents_verified,1,err))return false;
                return true;
              }();
              if(!add(report.temporary_restorations,1,err)||!accepted)return false;
            }
          }
        }
        return work.take(0);
      }();
      if(working.memory->current()!=working_baseline)return fail(err,errc::invalid_graph,ordinal,"RS global triple AB owner did not retire");
      if(!original&&!add(phases.working_restorations,1,err))return false;
      if(!prefix_completed||!add(phases.prefixes_completed,1,err))return false;
    }
    uint64_t covered{};if(!checked_add(report.candidates_scored,phases.covered_derivations,covered)||covered!=report.derivations)
      return fail(err,errc::invalid_graph,covered,"RS global triple did not cover the complete original product");
    const bool retired_a=retire_profile();const bool retired_b=retire_b_profile();
    if(!retired_a||!retired_b)return false;
    pair_display final{};
    const bool emitted=materialize_disjoint_product(display_finish::owned_verified,families,report.selected,destination,output,query,remaining(),final,err);
    report.verification=final.verification;
    if(!emission(final,report.final_work)||!emitted||!work.take(0))return false;
    if(final.verification.score!=upper||final.verification.ua_score!=upper_ua)
      return fail(err,errc::invalid_graph,report.selected_derivation,"RS global triple final ORIGINAL TOTAL/UA differs");
    for(unsigned side=0;side<3;++side)report.selected_row[side]=families[side]->data_->partition(report.selected[side].partition)->metrics;
    report.score=upper;report.ua_score=upper_ua;report.selected_identity=!report.selected_derivation;report.improved=upper<report.baseline_total;return true;
  }();
  if(!retire_profile())completed=false;
  if(!retire_b_profile())completed=false;
  phases.a_profile_fills=profile.fills;phases.a_profile_hits=profile.hits;
  phases.a_profile_capture_classes=profile.capture_classes;phases.a_profile_replay_classes=profile.replay_classes;
  phases.a_profile_work=profile.work;phases.a_profile_peak_payload_bytes=profile.peak_payload_bytes;
  phases.a_profile_peak_charge_bytes=profile.peak_charge_bytes;phases.a_profile_retirements=profile.retirements;
  phases.b_profile_fills=b_profile.fills;phases.b_profile_hits=b_profile.hits;
  phases.b_profile_capture_classes=b_profile.capture_classes;phases.b_profile_replay_classes=b_profile.replay_classes;
  phases.b_profile_work=b_profile.work;phases.b_profile_peak_payload_bytes=b_profile.peak_payload_bytes;
  phases.b_profile_peak_charge_bytes=b_profile.peak_charge_bytes;phases.b_profile_retirements=b_profile.retirements;
  // Context/binding/whole counters above are subsets. These phase counters
  // partition the operation, including all failed and cancelled prefixes.
  uint64_t phase_sum=report.identity_work;
  const uint64_t phases_work[]{phases.ab_work,phases.c_selector_work,phases.c_preparation_work,phases.c_correspondence_work,
    phases.bound_work,phases.candidate_score_work,phases.incumbent_work,report.final_work};
  bool counted=true;
  for(auto amount:phases_work)if(!add(phase_sum,amount,err)){counted=false;break;}
  if(counted&&phase_sum>report.work)counted=fail(err,errc::invalid_graph,0,"RS global triple phase accounting differs");
  completed=completed&&counted;
  if(counted)phases.control_work=report.work-phase_sum;
  report.candidate_work=phases.candidate_score_work;
  report.status=completed?rs_status::complete:part_failure(err);report.completed=report.optimal=report.verified=completed;
  if(!completed){destination.attempted_=true;rs_fold::release_backing(destination.storage_);destination.storage_=nullptr;
    report.baseline_total=report.score=report.ua_score=0;report.selected_derivation=none;report.selected_identity=report.improved=false;
    for(unsigned side=0;side<3;++side){report.selected[side]={};report.selected_row[side]={};}
    report.identity_verification.completed=report.verification.completed=false;
    report.identity_verification.score=report.identity_verification.ua_score=report.verification.score=report.verification.ua_score=0;
    if(report.identity_verification.prepared)report.identity_verification.status=report.status;
    if(report.verification.prepared)report.verification.status=report.status;
  }
  return completed;
}
bool rs_part_family::optimize_disjoint(const rs_part_family& second,rs_fold& destination,const load_options& output,
    memory_budget& query,rs_context_limits limits,uint64_t max_derivations,rs_part_pair_metrics& report,error& err) const noexcept {
  const rs_part_family* families[]{this,&second};
  return optimize_disjoint_product(families,destination,output,query,limits,max_derivations,report,err);
}
bool rs_part_family::optimize_disjoint(const rs_part_family& second,const rs_part_family& third,rs_fold& destination,
    const load_options& output,memory_budget& query,rs_context_limits limits,uint64_t max_derivations,
    rs_part_triple_metrics& report,error& err) const noexcept {
  const rs_part_family* families[]{this,&second,&third};
  return optimize_disjoint_product(families,destination,output,query,limits,max_derivations,report,err);
}
bool rs_part_family::optimize(rs_fold& destination,const load_options& output,memory_budget& query,
    rs_part_joint_limits options,rs_part_joint_metrics& report,error& err) const noexcept {
  return optimize_selected(finish_policy::owned_display,&destination,nullptr,output,query,options,report,err);
}
bool rs_part_family::select(rs_part_joint_selection& selection,const load_options& output,memory_budget& query,
    rs_part_joint_limits options,rs_part_joint_metrics& report,error& err) const noexcept {
  rs_part_joint_selection pending{};
  if(!optimize_selected(finish_policy::numeric_selection,nullptr,&pending,output,query,options,report,err))return false;
  selection=pending;return true;
}
bool rs_part_family::select_with_left_cache(rs_part_left_cache& cache,rs_part_joint_selection& selection,
    const load_options& output,memory_budget& query,rs_part_joint_limits options,rs_part_joint_metrics& report,error& err) const noexcept {
  rs_part_joint_selection pending{};
  if(!optimize_selected(finish_policy::numeric_selection,nullptr,&pending,output,query,options,report,err,&cache,this)){
    cache.metrics_.failed=true;cache.metrics_.cancelled=cache.metrics_.cancelled||report.cancelled;return false;
  }
  selection=pending;return true;
}
bool rs_part_family::prepare_and_select(const rs_fold& current,uint64_t cut,const rs_fold* const* sources,size_t source_count,
    const rs_part_family& expected,bool partitioned,bool cache_right,memory_budget& family,memory_budget& query,
    const load_options& output,rs_part_family_limits limits,rs_part_joint_selection& selection,
    rs_part_prepare_select_metrics& report,error& err) noexcept {
  return prepare_and_select_selected(prefix_check::current_carrier,0,current,cut,sources,source_count,expected,
    partitioned,cache_right,family,query,output,limits,selection,report,err);
}
bool rs_part_family::select_disjoint_prefix(const rs_part_pair_choice& a,const rs_part_family& expected,
    const rs_fold* const* sources,size_t source_count,uint64_t b_leaves,byte_view b_descendant,
    bool partitioned,bool cache_right,const load_options& working,memory_budget& family,memory_budget& query,
    const load_options& output,rs_part_family_limits limits,rs_part_joint_selection& selection,
    rs_part_prefix_select_metrics& report,error& err) const noexcept {
  return select_disjoint_prefix_selected(nullptr,a,expected,sources,source_count,b_leaves,b_descendant,partitioned,
    cache_right,rs_part_bound_policy::complete,working,family,query,output,limits,selection,report,err);
}
bool rs_part_family::select_disjoint_pair_prefix(const rs_part_family& second,const rs_part_pair_choice (&ab)[2],
    const rs_part_family& expected,const rs_fold* const* sources,size_t source_count,uint64_t c_leaves,byte_view c_descendant,
    bool partitioned,const load_options& working,memory_budget& family,memory_budget& query,const load_options& output,
    rs_part_family_limits limits,rs_part_joint_selection& selection,rs_part_pair_prefix_select_metrics& report,error& err) const noexcept {
  report={};rs_part_joint_selection pending{};
  const auto working_baseline=working.memory?working.memory->current():0;
  const auto output_baseline=output.memory?output.memory->current():0;
  const bool completed=[&]() noexcept {
    meter prefix_work{limits.kernel,report.prefix.work,report.cancelled,err};
    if(!prefix_work.take())return false;
    if(!usable()||!second.usable()||!expected.usable())
      return fail(err,errc::invalid_graph,0,"RS private AB prefix needs ready original families");
    if(!working.memory||!output.memory||working.memory==&family||working.memory==&query||working.memory==output.memory||
       &family==&query||output.memory==&family||output.memory==&query||working.memory==data_->memory||
       working.memory==second.data_->memory||working.memory==expected.data_->memory)
      return fail(err,errc::invalid_graph,0,"RS private AB prefix needs distinct working/family/query/output budgets");
    const auto* anchor=data_->source(0,err);const auto* original_b=second.data_->source(0,err);const auto* original_c=expected.data_->source(0,err);
    if(!anchor||!original_b||!original_c)return false;
    if(!anchor->shares_backing(*original_b)||!anchor->shares_backing(*original_c))
      return fail(err,errc::unsupported,0,"RS private AB prefix needs the same original carrier");
    const rs_part_family* originals[]{this,&second,&expected};
    for(const auto* original:originals){
      const auto guard=[&](const rs_fold& source) noexcept {
        if(!prefix_work.take())return false;
        if(working.memory==source.storage_->memory_||working.memory==source.storage_->observation_owner_->memory_)
          return fail(err,errc::invalid_graph,0,"RS private AB prefix aliases original source storage");
        return true;
      };
      if(!guard(*anchor))return false;
      for(const auto* pin:original->data_->pins)if(!guard(*pin))return false;
    }
    for(unsigned side=0;side<2;++side){
      if(!prefix_work.take())return false;
      const auto* part=originals[side]->data_->partition(ab[side].partition);uint64_t ordinal{};
      if(!part||ab[side].left>=part->options[0].size()||ab[side].right>=part->options[1].size()||
         !checked_mul(ab[side].left,part->metrics.slot_options[1],ordinal)||!checked_add(ordinal,ab[side].right,ordinal)||
         !checked_add(ordinal,part->metrics.derivation_offset,ordinal)||ordinal!=ab[side].derivation)
        return fail(err,errc::invalid_graph,side,"RS private AB prefix choice differs from original ordinal");
    }
    if(!ab[0].derivation&&!ab[1].derivation)
      return fail(err,errc::unsupported,0,"RS private AB prefix needs a nonidentity original tuple");
    uint64_t product{};const rs_part_family_limits ceilings{};
    if(!limits.max_derivations||limits.max_derivations>ceilings.max_derivations||
       !checked_mul(data_->metrics.derivations,second.data_->metrics.derivations,product)||
       !checked_mul(product,expected.data_->metrics.derivations,product)||!product||product>limits.max_derivations)
      return fail(err,errc::resource_limit,0,"RS private AB prefix original product exceeds limit");
    if(expected.data_->metrics.anchor_cut==anchor->root())
      return fail(err,errc::unsupported,0,"RS private AB prefix needs a proper C anchor");
    // AB's complete checked display guard remains shared with the public
    // whole-verified route. Check the two additional C intersections here.
    for(unsigned side=0;side<2;++side){
      auto a=anchor->begin_clade(originals[side]->data_->metrics.anchor_cut),c=anchor->begin_clade(expected.data_->metrics.anchor_cut);
      uint64_t av{},cv{};bool has_a=anchor->next_clade(a,av),has_c=anchor->next_clade(c,cv);
      while(has_a&&has_c){
        if(!prefix_work.take())return false;
        if(av==cv)return fail(err,errc::unsupported,av,"RS private AB/C anchors must be pairwise disjoint");
        if(av<cv)has_a=anchor->next_clade(a,av);else has_c=anchor->next_clade(c,cv);
      }
    }
    rs_fold prefix{};pair_display emitted{};auto next=limits;next.kernel.work.max_work-=report.prefix.work;
    const bool materialized=materialize_disjoint_selected(display_finish::immediate_selection,second,ab,prefix,
      working,query,next.kernel,emitted,err);
    const auto guard_work=report.prefix.work;report.prefix=emitted;
    if(!add(report.prefix.work,guard_work,err)||!materialized)return false;
    if(!report.prefix.completed||report.prefix.verified||report.prefix.verification.prepared||report.prefix.verification.completed)
      return fail(err,errc::invalid_graph,0,"RS private AB structural finish differs");
    next.kernel.work.max_work=limits.kernel.work.max_work-report.prefix.work;
    meter selector_work{next.kernel,report.selector_work,report.cancelled,err};
    if(!select_named_part(prefix,c_leaves,c_descendant,report.cut,selector_work))return false;
    auto original_members=original_c->begin_clade(expected.data_->metrics.anchor_cut),current_members=prefix.begin_clade(report.cut);
    for(;;){
      if(!selector_work.take())return false;
      uint64_t original{},current{};
      const auto has_original=original_c->next_clade(original_members,original),has_current=prefix.next_clade(current_members,current);
      if(has_original!=has_current||(has_original&&original!=current))
        return fail(err,errc::invalid_graph,report.cut,"RS private AB prefix current C clade differs");
      if(!has_original)break;
    }
    next.kernel.work.max_work-=report.selector_work;
    // Nothing above is a score authority. This same private carrier is now
    // freshly whole-scored by SELECT, after exact C correspondence/current D
    // construction, and before owner activation, UB or numeric publication.
    report.selection_attempted=true;
    return prepare_and_select_selected(prefix_check::current_carrier,0,prefix,report.cut,sources,source_count,expected,
      partitioned,false,family,query,output,next,pending,report.selection,err);
  }();
  report.work=report.prefix.work;
  const bool counted=add(report.work,report.selector_work,err)&&add(report.work,report.selection.work,err);
  report.cancelled=report.cancelled||report.prefix.cancelled||report.selection.cancelled;
  if(working.memory&&working.memory->current()!=working_baseline)
    return fail(err,errc::invalid_graph,0,"RS private AB prefix did not restore working storage");
  if(output.memory&&output.memory->current()!=output_baseline)
    return fail(err,errc::invalid_graph,0,"RS private AB prefix did not restore incumbent storage");
  if(completed&&counted&&limits.kernel.cancellation.stop_requested()){
    report.cancelled=true;
    return fail(err,errc::resource_limit,report.work,"RS private AB prefix cancelled before numeric publication");
  }
  report.completed=completed&&counted;
  if(report.completed)selection=pending;
  return report.completed;
}
bool rs_part_family::select_disjoint_prefix_with_left_cache(rs_part_left_cache& cache,const rs_part_pair_choice& a,
    const rs_part_family& expected,const rs_fold* const* sources,size_t source_count,uint64_t b_leaves,byte_view b_descendant,
    bool partitioned,bool cache_right,const load_options& working,memory_budget& family,memory_budget& query,
    const load_options& output,rs_part_family_limits limits,rs_part_joint_selection& selection,
    rs_part_prefix_select_metrics& report,error& err) const noexcept {
  return select_disjoint_prefix_with_left_cache(cache,a,expected,sources,source_count,b_leaves,b_descendant,partitioned,
    cache_right,rs_part_bound_policy::complete,working,family,query,output,limits,selection,report,err);
}
bool rs_part_family::select_disjoint_prefix_with_left_cache(rs_part_left_cache& cache,const rs_part_pair_choice& a,
    const rs_part_family& expected,const rs_fold* const* sources,size_t source_count,uint64_t b_leaves,byte_view b_descendant,
    bool partitioned,bool cache_right,rs_part_bound_policy policy,const load_options& working,memory_budget& family,memory_budget& query,
    const load_options& output,rs_part_family_limits limits,rs_part_joint_selection& selection,
    rs_part_prefix_select_metrics& report,error& err) const noexcept {
  const bool selected=select_disjoint_prefix_selected(&cache,a,expected,sources,source_count,b_leaves,b_descendant,partitioned,
    cache_right,policy,working,family,query,output,limits,selection,report,err);
  if(!selected){cache.metrics_.failed=true;cache.metrics_.cancelled=cache.metrics_.cancelled||report.cancelled;}
  return selected;
}
bool rs_part_family::select_disjoint_prefix_selected(rs_part_left_cache* left_cache,const rs_part_pair_choice& a,
    const rs_part_family& expected,const rs_fold* const* sources,size_t source_count,uint64_t b_leaves,byte_view b_descendant,
    bool partitioned,bool cache_right,rs_part_bound_policy policy,const load_options& working,memory_budget& family,memory_budget& query,
    const load_options& output,rs_part_family_limits limits,rs_part_joint_selection& selection,
    rs_part_prefix_select_metrics& report,error& err) const noexcept {
  report={};rs_part_joint_selection pending{};rs_part_display_metrics emitted{};
  if(policy!=rs_part_bound_policy::complete&&policy!=rs_part_bound_policy::tile_prefix)
    return fail(err,errc::invalid_graph,0,"RS private prefix bound policy is invalid");
  if(policy==rs_part_bound_policy::tile_prefix&&(!left_cache||!cache_right))
    return fail(err,errc::invalid_graph,0,"RS private prefix early bound needs cached BnB");
  const auto working_baseline=working.memory?working.memory->current():0;
  const bool completed=[&]() noexcept {
    meter prefix_work{limits.kernel,report.prefix_work,report.cancelled,err};
    if(!prefix_work.take())return false;
    if(!usable()||!expected.usable())return fail(err,errc::invalid_graph,0,"RS private prefix needs ready original families");
    if(!working.memory||working.memory==&family||working.memory==&query||working.memory==output.memory||
       working.memory==data_->memory||working.memory==expected.data_->memory)
      return fail(err,errc::invalid_graph,0,"RS private prefix needs a distinct working budget");
    const auto* anchor=data_->source(0,err);if(!anchor)return false;
    const auto* original_b=expected.data_->source(0,err);if(!original_b)return false;
    if(!anchor->shares_backing(*original_b))
      return fail(err,errc::unsupported,0,"RS private prefix needs the same original carrier");
    const auto guard=[&](const rs_fold& source) noexcept {
      if(!prefix_work.take())return false;
      if(working.memory==source.storage_->memory_||working.memory==source.storage_->observation_owner_->memory_)
        return fail(err,errc::invalid_graph,0,"RS private prefix aliases an original source budget");
      return true;
    };
    if(!guard(*anchor))return false;
    for(const auto* pin:data_->pins)if(!guard(*pin))return false;
    for(const auto* pin:expected.data_->pins)if(!guard(*pin))return false;
    const auto* part=data_->partition(a.partition);
    if(!part||a.left>=part->options[0].size()||a.right>=part->options[1].size())
      return fail(err,errc::invalid_graph,a.partition,"RS private prefix choice is outside its domain");
    uint64_t ordinal{};
    if(!checked_mul(a.left,part->metrics.slot_options[1],ordinal)||!checked_add(ordinal,a.right,ordinal)||
       !checked_add(part->metrics.derivation_offset,ordinal,ordinal))
      return fail(err,errc::overflow,0,"RS private prefix ordinal overflows");
    if(a.derivation!=ordinal)return fail(err,errc::invalid_graph,a.derivation,"RS private prefix ordinal differs");
    if(!ordinal)return fail(err,errc::unsupported,0,"RS private prefix needs a nonidentity A choice");
    auto ac=anchor->begin_clade(data_->metrics.anchor_cut),bc=anchor->begin_clade(expected.data_->metrics.anchor_cut);
    uint64_t av{},bv{};bool has_a=anchor->next_clade(ac,av),has_b=anchor->next_clade(bc,bv);
    while(has_a&&has_b){
      if(!prefix_work.take())return false;
      if(av==bv)return fail(err,errc::unsupported,av,"RS part pair anchors must be disjoint");
      if(av<bv)has_a=anchor->next_clade(ac,av);else has_b=anchor->next_clade(bc,bv);
    }
    rs_fold prefix{};auto prefix_limits=limits.kernel;prefix_limits.work.max_work-=report.prefix_work;
    const bool materialized=materialize_selected(display_finish::immediate_selection,a.partition,a.left,a.right,
      prefix,working,query,prefix_limits,emitted,err);
    if(!add(report.prefix_work,emitted.work,err))return false;
    report.materialized_nodes=emitted.materialized_nodes;report.materialized_clade_members=emitted.materialized_clade_members;
    report.topology_copy_bytes=emitted.topology_copy_bytes;report.prefix_emitted=materialized;
    if(!materialized)return false;
    report.prefix_contextual_total=emitted.contextual_total;
    auto next=limits;next.kernel.work.max_work-=report.prefix_work;
    meter selector_work{next.kernel,report.selector_work,report.cancelled,err};
    if(!select_named_part(prefix,b_leaves,b_descendant,report.cut,selector_work))return false;
    auto original_members=original_b->begin_clade(expected.data_->metrics.anchor_cut),current_members=prefix.begin_clade(report.cut);
    for(;;){
      if(!selector_work.take())return false;
      uint64_t original{},current{};
      const auto has_original=original_b->next_clade(original_members,original),has_current=prefix.next_clade(current_members,current);
      if(has_original!=has_current||(has_original&&original!=current))
        return fail(err,errc::invalid_graph,report.cut,"RS private prefix current B clade differs");
      if(!has_original)break;
    }
    next.kernel.work.max_work-=report.selector_work;
    // No A score is accepted from the caller. Its contextual TOTAL is made
    // here and checked against the fresh B context before SELECT's new whole
    // witness can activate its owner or establish any upper bound.
    report.selection_attempted=true;
    return prepare_and_select_selected(prefix_check::emitted_context,emitted.contextual_total,prefix,report.cut,
      sources,source_count,expected,partitioned,cache_right,family,query,output,next,pending,report.selection,err,left_cache,policy);
  }();
  report.work=report.prefix_work;
  const bool counted=add(report.work,report.selector_work,err)&&add(report.work,report.selection.work,err);
  report.cancelled=report.cancelled||emitted.cancelled||report.selection.cancelled;
  if(working.memory&&working.memory->current()!=working_baseline)
    return fail(err,errc::invalid_graph,0,"RS private prefix did not restore its working budget");
  report.completed=completed&&counted;
  if(report.completed)selection=pending;
  return report.completed;
}
bool rs_part_family::prepare_corresponding(rs_part_family& local,prefix_check check,uint64_t prefix_total,
    const rs_fold& current,uint64_t cut,const rs_fold* const* sources,size_t source_count,
    const rs_part_family& expected,bool partitioned,memory_budget& family,memory_budget& query,
    const load_options& output,rs_part_family_limits limits,rs_part_prepare_select_metrics& report,error& err,
    const rs_context* auxiliary_inside,active_profile* profile,const profile_binding* binding,profile_role role) noexcept {
    if(!expected.usable())return fail(err,errc::invalid_graph,0,"RS immediate selection needs a ready original domain");
    if(&query==expected.data_->memory||output.memory==expected.data_->memory)
      return fail(err,errc::invalid_graph,0,"RS immediate selection needs private output/query budgets");
    const auto* original_anchor=expected.data_->source(0,err);if(!original_anchor)return false;
    if(!current.fixed_storage())return fail(err,errc::unsupported,0,"RS immediate selection needs a fixed current carrier");
    if(current.storage_->observation_owner_!=original_anchor->storage_->observation_owner_)
      return fail(err,errc::unsupported,0,"RS immediate selection needs the same observation backing");
    const bool built=local.initialize_selected(current,cut,sources,source_count,family,query,limits,
      report.preparation,partitioned,seed_policy::immediate_search,err,&expected.data_->context,&report.inside_reuse,auxiliary_inside,
      nullptr,profile,binding,role);
    if(!add(report.work,report.preparation.work,err)||!built)return false;
    const auto before=report.work;meter work{limits.kernel,report.work,report.cancelled,err};
    const auto same_shape=[&](rs_part_option_view left,rs_part_option_view right) noexcept {
      struct nodes {uint64_t left{},right{};};buffer<nodes> stack{query,true};
      if(!stack.push({left.node,right.node},err))return false;
      query.note_copy(sizeof(nodes));
      while(!stack.empty()){
        if(!work.take())return false;
        const auto at=stack[stack.size()-1];stack.pop();
        const auto* x=left.source->node(at.left);const auto* y=right.source->node(at.right);
        if(!x||!y)return fail(err,errc::invalid_graph,0,"RS conditioned B option node is unavailable");
        if(x->logical_leaf!=none||y->logical_leaf!=none){
          if(x->logical_leaf!=y->logical_leaf)return fail(err,errc::invalid_graph,0,"RS conditioned B option order differs");
          continue;
        }
        const auto* xp=left.source->partition(x->partitions_begin);const auto* yp=right.source->partition(y->partitions_begin);
        if(x->partition_count!=1||y->partition_count!=1||!xp||!yp||xp->slot_count!=2||yp->slot_count!=2)
          return fail(err,errc::invalid_graph,0,"RS conditioned B option is not fixed binary");
        for(unsigned side=0;side<2;++side){
          const auto* xs=left.source->slot(xp->slots_begin+side);const auto* ys=right.source->slot(yp->slots_begin+side);
          if(!xs||!ys||xs->alternative_count!=1||ys->alternative_count!=1)
            return fail(err,errc::invalid_graph,0,"RS conditioned B option has choices");
          const auto xn=left.source->alternative(xs->alternatives_begin),yn=right.source->alternative(ys->alternatives_begin);
          if(xn>=at.left||yn>=at.right)return fail(err,errc::invalid_graph,0,"RS conditioned B option child order is invalid");
          if(!stack.push({xn,yn},err))return false;
          query.note_copy(sizeof(nodes));
        }
      }
      return true;
    };
    const bool corresponds=[&]() noexcept {
      if(check==prefix_check::emitted_context){
        if(!work.take())return false;
        if(prefix_total!=local.data_->metrics.context.identity_total)
          return fail(err,errc::invalid_graph,cut,"RS private prefix/B context TOTAL differs");
      }
      if(local.data_->partition_count!=expected.data_->partition_count||
         local.data_->metrics.derivations!=expected.data_->metrics.derivations)
        return fail(err,errc::invalid_graph,0,"RS conditioned B domain differs from original");
      for(uint64_t p=0;p<local.data_->partition_count;++p){
        if(!work.take())return false;
        const auto* original=expected.data_->partition(p);const auto* current_part=local.data_->partition(p);
        const auto& a=original->metrics;const auto& b=current_part->metrics;
        if(a.slot_leaves[0]!=b.slot_leaves[0]||a.slot_leaves[1]!=b.slot_leaves[1]||
           a.slot_options[0]!=b.slot_options[0]||a.slot_options[1]!=b.slot_options[1]||
           a.derivation_offset!=b.derivation_offset||a.derivations!=b.derivations)
          return fail(err,errc::invalid_graph,p,"RS conditioned B row differs from original");
        for(unsigned side=0;side<2;++side)for(size_t choice=0;choice<original->options[side].size();++choice){
          if(!work.take())return false;
          const auto old=original->options[side][choice],now=current_part->options[side][choice];
          const auto* old_source=expected.data_->source(old.source,err);if(!old_source)return false;
          const auto* new_source=local.data_->source(now.source,err);if(!new_source)return false;
          if(&family==old_source->storage_->memory_||&query==old_source->storage_->memory_||
             output.memory==old_source->storage_->memory_||&family==old_source->storage_->observation_owner_->memory_||
             &query==old_source->storage_->observation_owner_->memory_||output.memory==old_source->storage_->observation_owner_->memory_)
            return fail(err,errc::invalid_graph,0,"RS immediate selection aliases an original source budget");
          if(!same_shape({old_source,old.node},{new_source,now.node}))return false;
        }
      }
      return true;
    }();
    report.correspondence_work=report.work-before;report.correspondence_completed=corresponds;
    if(!corresponds)return false;
    if(profile&&!profile->commit(role,err))return false;
    return true;
}
bool rs_part_family::prepare_and_select_selected(prefix_check check,uint64_t prefix_total,const rs_fold& current,uint64_t cut,
    const rs_fold* const* sources,size_t source_count,const rs_part_family& expected,bool partitioned,bool cache_right,
    memory_budget& family,memory_budget& query,const load_options& output,rs_part_family_limits limits,
    rs_part_joint_selection& selection,rs_part_prepare_select_metrics& report,error& err,rs_part_left_cache* left_cache,
    rs_part_bound_policy policy) noexcept {
  report={};rs_part_family local{};rs_part_joint_selection pending{};
  const bool completed=[&]() noexcept {
    if(!prepare_corresponding(local,check,prefix_total,current,cut,sources,source_count,expected,partitioned,
        family,query,output,limits,report,err))return false;
    rs_part_joint_limits options{};options.kernel=limits.kernel;options.kernel.work.max_work-=report.work;
    options.bnb=true;options.cache_right=cache_right;options.bound_early_cut=policy==rs_part_bound_policy::tile_prefix;
    const bool searched=local.optimize_selected(finish_policy::prepared_numeric_selection,nullptr,&pending,
      output,query,options,report.search,err,left_cache,&expected);
    if(!add(report.work,report.search.work,err)||!searched)return false;
    if(!pending.completed||!pending.verified||report.search.verified||report.search.final_display.materialized)
      return fail(err,errc::invalid_graph,0,"RS immediate numeric selection finish differs");
    return true;
  }();
  report.cancelled=report.cancelled||report.preparation.cancelled||report.search.cancelled;
  report.completed=completed;
  if(completed)selection=pending;
  return completed;
}
bool rs_part_family::bound_selected(uint64_t partition,uint64_t left,const rs_fold& carrier,
    memory_budget& query,rs_context_limits limits,rs_part_joint_metrics& report,uint64_t& total,error& err) const noexcept {
  meter work{limits,report.work,report.cancelled,err};
  const auto* anchor=&carrier;const auto* part=data_->partition(partition);
        total=0;const auto a=part->options[0][size_t(left)];const auto* ls=data_->source(a.source,err);if(!ls)return false;
        rs_context_detail::fixed_tree lt{query};
        if(!rs_context_detail::prepare_tree(*ls,a.node,a.node,lt,work))return false;
        const auto width=report.classes<limits.tile_classes?report.classes:limits.tile_classes;uint64_t cells{};
        if(!width||!checked_mul(lt.nodes.size(),width,cells)||cells>__SIZE_MAX__||width>__SIZE_MAX__)
          return fail(err,errc::overflow,0,"RS part bound tile span overflows");
        buffer<rs_context_detail::message> lm{query,true},rm{query,true};
        buffer<rs_context_detail::cost_row> raw{query,true},right_min{query,true};
        if(!lm.resize(size_t(cells),err)||!raw.resize(size_t(width),err)||!right_min.resize(size_t(width),err))return false;
        if(width>report.max_tile_classes)report.max_tile_classes=width;
        for(uint64_t first=0;first<report.classes;){
          if(!work.take()||!add(report.tiles,1,err))return false;
          const auto remaining=report.classes-first,columns=remaining<width?remaining:width;
          if(!rs_context_detail::inside_tile(*anchor,anchor->observations(),lt,first,columns,width,lm,raw,work,report.node_class_cells))return false;
          for(uint64_t c=0;c<columns;++c)for(unsigned state=0;state<4;++state){
            if(!work.take())return false;
            right_min[size_t(c)].cost[state]=none;
          }
          for(const auto& b:part->options[1]){
            if(!work.take())return false;
            const auto* rs=data_->source(b.source,err);if(!rs)return false;
            rs_context_detail::fixed_tree rt{query};
            if(!rs_context_detail::prepare_tree(*rs,b.node,b.node,rt,work))return false;
            if(!checked_mul(rt.nodes.size(),width,cells)||cells>__SIZE_MAX__)
              return fail(err,errc::overflow,0,"RS part right bound tile span overflows");
            if(!rm.resize(size_t(cells),err)||!rs_context_detail::inside_tile(*anchor,anchor->observations(),rt,
                first,columns,width,rm,raw,work,report.node_class_cells))return false;
            for(uint64_t c=0;c<columns;++c)for(unsigned state=0;state<4;++state){
              if(!work.take())return false;
              uint64_t value{};
              if(!response(rm[size_t(c)],state,value,err))return false;
              auto& minimum=right_min[size_t(c)].cost[state];if(value<minimum)minimum=value;
            }
          }
          for(uint64_t c=0;c<columns;++c){
            if(!work.take())return false;
            const auto* context=data_->context.row(first+c);const auto* cls=anchor->observations().class_info(first+c);
            if(!context||!cls||context->class_id!=first+c||context->representative_site!=cls->representative_site||
               context->weight!=cls->weight||context->reference!=cls->reference)
              return fail(err,errc::invalid_graph,first+c,"RS part bound context/class binding differs");
            auto best=none;
            for(unsigned state=0;state<4;++state){
              if(!work.take())return false;
              uint64_t value{},sum{};
              if(!response(lm[size_t(c)],state,value,err)||
                 !rs_context_detail::sum_cost(value,right_min[size_t(c)].cost[state],sum,err)||
                 !rs_context_detail::sum_cost(sum,context->incoming[state],sum,err))return false;
              if(sum<best)best=sum;
            }
            if(best==none)return fail(err,errc::invalid_graph,first+c,"RS part bound has no feasible state");
            uint64_t weighted{};
            if(!checked_mul(best,cls->weight,weighted)||!checked_add(total,weighted,total))
              return fail(err,errc::overflow,first+c,"RS part weighted bound overflows");
          }
          first+=columns;
        }
        return work.take(0);

}
bool rs_part_family::optimize_selected(finish_policy finish,rs_fold* destination,rs_part_joint_selection* selection,
    const load_options& output,memory_budget& query,rs_part_joint_limits options,
    rs_part_joint_metrics& report,error& err,rs_part_left_cache* left_cache,const rs_part_family* expected) const noexcept {
  report={};report.bnb=options.bnb;report.cache_requested=options.cache_right;
  report.bound_early_cut_requested=options.bound_early_cut;
  const bool owned=finish==finish_policy::owned_display;
  const bool immediate=finish==finish_policy::prepared_numeric_selection;
  if(owned&&destination->attempted_){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS part joint output initialized twice");}
  const auto& limits=options.kernel;meter work{limits,report.work,report.cancelled,err};
  uint64_t selected_partition{},selected_left{},selected_right{},upper{},upper_ua{};
  const bool completed=[&]() noexcept {
    if(immediate?(!data_||data_->ready||!data_->metrics.prepared||data_->metrics.seed_verified):!usable())
      return fail(err,errc::invalid_graph,0,"RS part joint family is unavailable");
    if(options.cache_right&&!options.bnb)return fail(err,errc::invalid_graph,0,"RS part RIGHT cache requires BnB");
    if(options.bound_early_cut&&(!options.bnb||!options.cache_right))
      return fail(err,errc::invalid_graph,0,"RS part early bound cutoff requires cached BnB");
    if(left_cache&&(!options.bnb||!options.cache_right||!expected||!expected->usable()||
        left_cache->memory_!=&query||left_cache->metrics_.failed))
      return fail(err,errc::invalid_graph,0,"RS LEFT cache needs a live original cached BnB query");
    const auto* anchor=data_->source(0,err);if(!anchor)return false;
    const auto guard=[&](const rs_fold& source) noexcept {
      if(!output.memory||output.memory==&query||output.memory==data_->memory||&query==data_->memory||
         output.memory==source.storage_->memory_||&query==source.storage_->memory_||
         output.memory==source.storage_->observation_owner_->memory_||&query==source.storage_->observation_owner_->memory_)
        return fail(err,errc::invalid_graph,0,"RS part joint needs distinct private output/query budgets");
      return true;
    };
    if(!work.take()||!guard(*anchor))return false;
    for(const auto* pin:data_->pins)if(!work.take()||!guard(*pin))return false;
    if(!limits.tile_classes)return fail(err,errc::invalid_graph,0,"RS part joint tile width must be positive");
    if(output.root_boundary.storage||output.root_boundary.genome.id||output.root_boundary.genome.count)
      return fail(err,errc::unsupported,0,"RS part joint retains original fixed reference UA");
    report.classes=data_->metrics.classes;report.sites=data_->metrics.sites;report.logical_leaves=data_->metrics.logical_leaves;
    report.part_leaves=data_->metrics.part_leaves;report.derivations=data_->metrics.derivations;
    report.partition_count=data_->partition_count;
    if(report.classes>limits.max_classes)return fail(err,errc::resource_limit,report.classes,"RS part joint class limit reached");
    report.output_baseline_bytes=output.memory->current();
    // Initialization's verification is not a free upper bound for this call.
    // Independently rescore the entire pinned carrier within this work cap.
    const bool seeded=anchor->score({limits.work.max_work-report.work},report.identity_verification,err,&query);
    report.identity_work=report.identity_verification.work;
    if(!add(report.work,report.identity_work,err)||!seeded||!work.take(0))return false;
    if(immediate){
      if(report.identity_verification.score!=data_->metrics.context.identity_total||
         report.identity_verification.ua_score!=data_->metrics.context.baseline_ua)
        return fail(err,errc::invalid_graph,0,"RS part joint identity differs from fresh context");
      // Only this fresh full query witness activates the private local owner
      // for strict-incumbent materialization. It never escapes this operation.
      data_->metrics.seed_score=report.identity_verification.score;
      data_->metrics.seed_ua_score=report.identity_verification.ua_score;
      data_->metrics.seed_verified=true;data_->ready=true;
    }else if(report.identity_verification.score!=data_->metrics.seed_score||report.identity_verification.ua_score!=data_->metrics.seed_ua_score)
      return fail(err,errc::invalid_graph,0,"RS part joint identity differs from frozen context");
    report.identity_verifications=1;report.candidates_scored=1;report.prepared=true;
    upper=report.identity_verification.score;upper_ua=report.identity_verification.ua_score;
    report.baseline_total=upper;
    const auto consume=[&](const rs_part_display_metrics& scored,uint64_t& phase) noexcept {
      if(!add(report.work,scored.work,err)||!add(phase,scored.work,err)||!add(report.tiles,scored.tiles,err)||
         !add(report.node_class_cells,scored.node_class_cells,err))return false;
      if(scored.max_tile_classes>report.max_tile_classes)report.max_tile_classes=scored.max_tile_classes;
      report.cancelled=report.cancelled||scored.cancelled;
      return work.take(0);
    };
    // Every bound's topology/message buffers retire here, before final output.
    const bool searched=[&]() noexcept {
      // The cached path reuses one compiled subtree/message tile for the
      // sequential RIGHT extraction and LEFT prefix passes. Only four costs
      // per global class survive extraction; there is no node*class cache.
      rs_context_detail::fixed_tree cached_tree{query};
      buffer<rs_context_detail::message> cached_messages{query,true};
      buffer<rs_context_detail::cost_row> cached_raw{query,true},right_cache{query,true};
      const part_partition* part{};uint64_t current_partition{};bool left_binding_checked{};
      const auto width=report.classes<limits.tile_classes?report.classes:limits.tile_classes;
      const auto prepare_cached_tree=[&](const rs_fold& source,uint64_t node,bool right) noexcept {
        if(!rs_context_detail::prepare_tree(source,node,node,cached_tree,work))return false;
        if(right&&!add(report.right_topologies_prepared,1,err))return false;
        uint64_t cells{};
        if(!width||width>__SIZE_MAX__||!checked_mul(cached_tree.nodes.size(),width,cells)||cells>__SIZE_MAX__)
          return fail(err,errc::overflow,0,"RS part cached tile span overflows");
        if(!cached_messages.resize(size_t(cells),err)||!cached_raw.resize(size_t(width),err))return false;
        if(width>report.max_tile_classes)report.max_tile_classes=width;
        return true;
      };
      const auto prepare_right_cache=[&]() noexcept {
        const auto before=report.work;
        const bool extracted=[&]() noexcept {
          if(!work.take())return false;
          uint64_t bytes{};
          if(report.classes>__SIZE_MAX__||!checked_mul(report.classes,sizeof(rs_context_detail::cost_row),bytes)||bytes>__SIZE_MAX__)
            return fail(err,errc::overflow,0,"RS part RIGHT cache span overflows");
          report.right_cache_payload_bytes=bytes;
          const auto baseline=query.current();
          if(!right_cache.resize(size_t(report.classes),err))return false;
          report.right_cache_rows=right_cache.size();const auto charge=query.current()-baseline;
          if(charge>report.right_cache_charge_bytes)report.right_cache_charge_bytes=charge;
          // Generic resize zero-fill follows rs_limits; the explicit infinity
          // initialization and subsequent response operations are work-metered.
          for(auto& row:right_cache)for(unsigned state=0;state<4;++state){
            if(!work.take())return false;
            row.cost[state]=none;
          }
          for(const auto& option:part->options[1]){
            if(!work.take())return false;
            const auto* source=data_->source(option.source,err);if(!source)return false;
            if(!prepare_cached_tree(*source,option.node,true))return false;
            for(uint64_t first=0;first<report.classes;){
              if(!work.take()||!add(report.right_cache_tiles,1,err)||!add(report.tiles,1,err))return false;
              const auto remaining=report.classes-first,columns=remaining<width?remaining:width;
              const auto before_cells=report.right_cache_node_class_cells;
              const bool loaded=rs_context_detail::inside_tile(*anchor,anchor->observations(),cached_tree,first,columns,width,
                  cached_messages,cached_raw,work,report.right_cache_node_class_cells);
              if(!add(report.node_class_cells,report.right_cache_node_class_cells-before_cells,err)||!loaded)return false;
              for(uint64_t c=0;c<columns;++c)for(unsigned state=0;state<4;++state){
                if(!work.take())return false;
                uint64_t value{};
                if(!response(cached_messages[size_t(c)],state,value,err)||!add(report.right_cache_response_updates,1,err))return false;
                auto& minimum=right_cache[size_t(first+c)].cost[state];if(value<minimum)minimum=value;
              }
              first+=columns;
            }
            if(!add(report.right_cache_options_completed,1,err))return false;
          }
          return work.take(0);
        }();
        if(!add(report.right_cache_work,report.work-before,err)||!extracted)return false;
        if(!add(report.right_cache_partitions_prepared,1,err))return false;
        report.cache_prepared=true;return true;
      };
      const auto bind_left_cache=[&]() noexcept {
        if(left_binding_checked)return true;
        auto& cache=*left_cache;const auto before=report.work,bytes_before=query.current();
        const bool bound=[&]() noexcept {
          if(!work.take())return false;
          const auto* original=expected->data_->source(0,err);if(!original)return false;
          if(anchor->storage_->observation_owner_!=original->storage_->observation_owner_)
            return fail(err,errc::unsupported,0,"RS LEFT cache observations differ from original B");
          if(!cache.data_){
            auto* allocation=query.allocate(sizeof(rs_part_left_cache::state),err);if(!allocation)return false;
            cache.data_=::new(allocation) rs_part_left_cache::state{query};auto& stored=*cache.data_;
            uint64_t counts[2]{};
            for(uint64_t p=0;p<expected->data_->partition_count;++p){
              if(!work.take())return false;
              for(unsigned side=0;side<2;++side)
                if(!checked_add(counts[side],expected->data_->partition(p)->options[side].size(),counts[side]))
                  return fail(err,errc::overflow,p,"RS LEFT cache option span overflows");
            }
            uint64_t pin_count{};
            if(!checked_add(counts[0],counts[1],pin_count)||pin_count>__SIZE_MAX__||
               counts[0]>__SIZE_MAX__||counts[1]>__SIZE_MAX__||expected->data_->partition_count>__SIZE_MAX__)
              return fail(err,errc::overflow,0,"RS LEFT cache binding span overflows");
            if(!stored.partitions.resize(size_t(expected->data_->partition_count),err)||
               !stored.bindings[0].resize(size_t(counts[0]),err)||!stored.bindings[1].resize(size_t(counts[1]),err)||
               !stored.entries.resize(size_t(counts[0]),err))return false;
            cache.metrics_.entries=counts[0];
            if(!stored.carrier.share_from(*original,err))return false;
            uint64_t at[2]{};
            for(uint64_t p=0;p<expected->data_->partition_count;++p){
              if(!work.take())return false;
              const auto* row=expected->data_->partition(p);stored.partitions[size_t(p)]={row->metrics,{at[0],at[1]}};
              query.note_copy(sizeof(left_cache_partition));
              for(unsigned side=0;side<2;++side)for(auto option:row->options[side]){
                if(!work.take())return false;
                const auto* source=expected->data_->source(option.source,err);if(!source)return false;
                if(!stored.prepare_pins(size_t(pin_count),err))return false;
                auto* pin=stored.pin_source(*source,err);if(!pin)return false;
                auto& binding=stored.bindings[side][size_t(at[side]++)];
                binding={pin,option.node};query.note_copy(sizeof(left_cache_binding));
              }
            }
            if(!work.take(0))return false;
            stored.bound=true;
          }
          const auto& stored=*cache.data_;
          if(!stored.bound||!stored.carrier.shares_backing(*original)||
             stored.carrier.storage_->observation_owner_!=anchor->storage_->observation_owner_||
             stored.partitions.size()!=expected->data_->partition_count||
             stored.carrier.observations().class_count()!=report.classes||
             stored.carrier.observations().site_count()!=report.sites||
             stored.carrier.observations().leaf_count()!=report.logical_leaves)
            return fail(err,errc::unsupported,0,"RS LEFT cache original carrier/class binding differs");
          for(uint64_t p=0;p<expected->data_->partition_count;++p){
            if(!work.take())return false;
            const auto* row=expected->data_->partition(p);const auto& saved=stored.partitions[size_t(p)];
            const auto& a=row->metrics;const auto& b=saved.row;
            if(a.slot_leaves[0]!=b.slot_leaves[0]||a.slot_leaves[1]!=b.slot_leaves[1]||
               a.slot_options[0]!=b.slot_options[0]||a.slot_options[1]!=b.slot_options[1]||
               a.derivation_offset!=b.derivation_offset||a.derivations!=b.derivations)
              return fail(err,errc::invalid_graph,p,"RS LEFT cache original partition differs");
            for(unsigned side=0;side<2;++side)for(size_t choice=0;choice<row->options[side].size();++choice){
              if(!work.take())return false;
              const auto option=row->options[side][choice];const auto* source=expected->data_->source(option.source,err);if(!source)return false;
              const auto& saved_option=stored.bindings[side][size_t(saved.begin[side])+choice];
              if(option.node!=saved_option.node||!saved_option.source||!saved_option.source->shares_backing(*source))
                return fail(err,errc::invalid_graph,p,"RS LEFT cache original ordered option differs");
            }
          }
          return work.take(0);
        }();
        if(!add(cache.metrics_.charge_bytes,query.current()-bytes_before,err)||
           !add(cache.metrics_.binding_work,report.work-before,err)||!add(cache.metrics_.work,report.work-before,err)||!bound)return false;
        left_binding_checked=true;return true;
      };
      const auto prepare_left_entry=[&](uint64_t left,const left_cache_entry*& result) noexcept {
        if(!bind_left_cache())return false;
        auto& cache=*left_cache;auto& stored=*cache.data_;
        const auto requested=stored.partitions[size_t(current_partition)].begin[0]+left;
        auto* entry=stored.entries[size_t(requested)];
        if(entry&&entry->ready){
          const auto before=report.work;const bool hit=work.take();
          if(!add(cache.metrics_.work,report.work-before,err)||!hit||!add(cache.metrics_.hits,1,err))return false;
          result=entry;return true;
        }
        const auto before=report.work;
        const bool prepared=[&]() noexcept {
          if(!work.take())return false;
          uint64_t bytes{};
          if(report.classes>__SIZE_MAX__||!checked_mul(report.classes,sizeof(rs_context_detail::cost_row),bytes)||bytes>__SIZE_MAX__)
            return fail(err,errc::overflow,0,"RS LEFT cache row span overflows");
          rs_context_detail::inside_dag dag{query};buffer<uint64_t> selected_entries{query,true};
          // The first eligible miss fills every eligible root. Identity-only
          // p0 still needs no bound; nonzero partitions are never skipped.
          for(size_t p=0;p<stored.partitions.size();++p){
            const auto& row=stored.partitions[p];
            if(!p&&row.row.slot_options[0]==1&&row.row.slot_options[1]==1)continue;
            for(uint64_t choice=0;choice<row.row.slot_options[0];++choice){
              if(!work.take())return false;
              const auto index=row.begin[0]+choice;auto*& next=stored.entries[size_t(index)];
              if(next)return fail(err,errc::invalid_graph,index,"RS LEFT batch found an incomplete entry");
              const auto allocation_before=query.current();
              const bool allocated=[&]() noexcept {
                auto* allocation=query.allocate(sizeof(left_cache_entry),err);if(!allocation)return false;
                next=::new(allocation) left_cache_entry{query};
                if(!next->rows.resize(size_t(report.classes),err))return false;
                return add(cache.metrics_.rows,report.classes,err)&&add(cache.metrics_.payload_bytes,bytes,err);
              }();
              if(!add(cache.metrics_.charge_bytes,query.current()-allocation_before,err)||!allocated||
                 !selected_entries.push(index,err))return false;
              query.note_copy(sizeof(uint64_t));
            }
          }
          if(selected_entries.empty())return fail(err,errc::invalid_graph,0,"RS LEFT batch has no eligible roots");
          const auto compile_before=report.work;
          const bool compiled=[&]() noexcept {
            rs_context_detail::fixed_tree tree{query};
            buffer<uint64_t> local{query,true},table{query,true},kids{query,true};
            const auto mix=[](uint64_t value) noexcept {
              value=(value^(value>>30))*uint64_t{0xbf58476d1ce4e5b9ULL};
              value=(value^(value>>27))*uint64_t{0x94d049bb133111ebULL};return value^(value>>31);
            };
            const auto hash_key=[&](uint64_t leaf,const uint64_t* children,uint64_t count,uint64_t& hash) noexcept {
              hash=mix(leaf==none?uint64_t{0x91e10da5c79e7b1dULL}^count:leaf^uint64_t{0xd1b54a32d192ed03ULL});
              for(uint64_t c=0;c<count;++c){if(!work.take())return false;hash=mix(hash^mix(children[size_t(c)]+uint64_t{0x9e3779b97f4a7c15ULL}));}
              return true;
            };
            const auto grow=[&]() noexcept {
              if(table.size()>__SIZE_MAX__/2)return fail(err,errc::overflow,0,"RS LEFT DAG index overflows");
              const auto capacity=table.empty()?size_t{16}:table.size()*2;
              if(!table.resize(capacity,err))return false;
              for(auto& slot:table){if(!work.take())return false;slot=0;}
              query.note_copy(table.size()*sizeof(uint64_t));
              for(size_t id=0;id<dag.nodes.size();++id){
                const auto& node=dag.nodes[id];uint64_t hash{};
                if(!hash_key(node.logical_leaf,node.child_count?dag.children.data()+size_t(node.children_begin):nullptr,node.child_count,hash))return false;
                auto slot=size_t(hash)&(capacity-1);
                for(;;){
                  if(!work.take()||!add(cache.metrics_.dag_intern_probes,1,err))return false;
                  if(!table[slot])break;
                  slot=(slot+1)&(capacity-1);
                }
                table[slot]=id+1;query.note_copy(sizeof(uint64_t));
              }
              return true;
            };
            for(auto index:selected_entries){
              if(!work.take())return false;
              const auto& binding=stored.bindings[0][size_t(index)];
              if(!rs_context_detail::prepare_tree(*binding.source,binding.node,binding.node,tree,work)||
                 !add(cache.metrics_.topologies_prepared,1,err)||!add(cache.metrics_.dag_source_nodes,tree.nodes.size(),err)||
                 !local.resize(tree.nodes.size(),err))return false;
              // One original binding/observation namespace. Exact leaf ranks
              // and ordered canonical child IDs are the complete key; hashes
              // only locate candidates and never decide equality.
              for(size_t id=tree.nodes.size();id-- >0;){
                if(!work.take())return false;
                const auto& source=tree.nodes[id];
                if(source.child_count>__SIZE_MAX__)return fail(err,errc::overflow,id,"RS LEFT DAG child count overflows");
                if(!kids.resize(size_t(source.child_count),err))return false;
                for(uint64_t c=0;c<source.child_count;++c){
                  if(!work.take())return false;
                  const auto child=tree.children[size_t(source.children_begin+c)];
                  if(child<=id||child>=tree.nodes.size()||local[size_t(child)]>=dag.nodes.size())
                    return fail(err,errc::invalid_graph,id,"RS LEFT DAG source child order differs");
                  kids[size_t(c)]=local[size_t(child)];query.note_copy(sizeof(uint64_t));
                }
                if(table.empty()||dag.nodes.size()>=table.size()/2){if(!grow())return false;}
                uint64_t hash{};if(!hash_key(source.logical_leaf,kids.data(),kids.size(),hash))return false;
                auto slot=size_t(hash)&(table.size()-1);
                for(;;){
                  if(!work.take()||!add(cache.metrics_.dag_intern_probes,1,err))return false;
                  if(!table[slot]){
                    const auto first=dag.children.size();
                    for(auto child:kids){
                      if(!work.take()||!dag.children.push(child,err))return false;
                      query.note_copy(sizeof(uint64_t));
                    }
                    if(!dag.nodes.push({source.logical_leaf,first,kids.size()},err))return false;
                    query.note_copy(sizeof(rs_context_detail::inside_dag_node));
                    local[id]=dag.nodes.size()-1;table[slot]=dag.nodes.size();query.note_copy(2*sizeof(uint64_t));
                    cache.metrics_.dag_unique_nodes=dag.nodes.size();cache.metrics_.dag_unique_edges=dag.children.size();break;
                  }
                  const auto canonical=table[slot]-1;const auto& node=dag.nodes[size_t(canonical)];
                  bool equal=node.logical_leaf==source.logical_leaf&&node.child_count==kids.size();
                  if(equal)for(size_t c=0;c<kids.size();++c){
                    if(!work.take())return false;
                    if(dag.children[size_t(node.children_begin)+c]!=kids[c]){equal=false;break;}
                  }
                  if(equal){local[id]=canonical;query.note_copy(sizeof(uint64_t));break;}
                  slot=(slot+1)&(table.size()-1);
                }
              }
              if(!work.take()||!dag.roots.push(local[size_t(tree.cut)],err))return false;
              query.note_copy(sizeof(uint64_t));
            }
            return work.take(0);
          }();
          if(!add(cache.metrics_.dag_compile_work,report.work-compile_before,err)||!compiled)return false;
          // Source compiler/index buffers have retired before the tiled plane.
          uint64_t cells{};
          if(!checked_mul(dag.nodes.size(),width,cells)||cells>__SIZE_MAX__)
            return fail(err,errc::overflow,0,"RS LEFT DAG tile span overflows");
          buffer<rs_context_detail::message> plane{query,true};if(!plane.resize(size_t(cells),err))return false;
          for(uint64_t first=0;first<report.classes;){
            if(!work.take()||!add(report.tiles,1,err)||!add(cache.metrics_.tiles,1,err))return false;
            const auto remaining=report.classes-first,columns=remaining<width?remaining:width;
            const auto before_cells=cache.metrics_.node_class_cells;
            const bool loaded=rs_context_detail::inside_dag_tile(*anchor,anchor->observations(),dag,first,columns,width,
              plane,work,cache.metrics_.node_class_cells);
            if(!add(report.node_class_cells,cache.metrics_.node_class_cells-before_cells,err)||!loaded)return false;
            for(size_t root=0;root<dag.roots.size();++root){
              auto* destination=stored.entries[size_t(selected_entries[root])];
              for(uint64_t c=0;c<columns;++c)for(unsigned state=0;state<4;++state){
                if(!work.take()||!response(plane[size_t(dag.roots[root]*width+c)],state,destination->rows[size_t(first+c)].cost[state],err))return false;
                query.note_copy(sizeof(uint64_t));
              }
            }
            first+=columns;
          }
          uint64_t completed_entries{},completed_batches{};
          if(!checked_add(cache.metrics_.entries_prepared,selected_entries.size(),completed_entries)||
             !checked_add(cache.metrics_.dag_batches_prepared,1,completed_batches))
            return fail(err,errc::overflow,0,"RS LEFT batch completion counter overflows");
          if(!work.take(selected_entries.size()))return false;
          for(auto index:selected_entries)stored.entries[size_t(index)]->ready=true;
          cache.metrics_.entries_prepared=completed_entries;cache.metrics_.dag_batches_prepared=completed_batches;
          return true;
        }();
        if(!add(cache.metrics_.work,report.work-before,err)||!prepared)return false;
        result=stored.entries[size_t(requested)];
        return result&&result->ready?true:fail(err,errc::invalid_graph,requested,"RS LEFT batch did not prepare requested root");
      };
      const auto cached_prefix_bound=[&](uint64_t left,uint64_t& total) noexcept {
        total=0;const auto option=part->options[0][size_t(left)];const auto* source=data_->source(option.source,err);if(!source)return false;
        const left_cache_entry* cached_left{};
        if(left_cache){if(!prepare_left_entry(left,cached_left))return false;}
        else if(!prepare_cached_tree(*source,option.node,false))return false;
        for(uint64_t first=0;first<report.classes;){
          if(!work.take()||(!left_cache&&!add(report.tiles,1,err)))return false;
          const auto remaining=report.classes-first,columns=remaining<width?remaining:width;
          if(!left_cache&&!rs_context_detail::inside_tile(*anchor,anchor->observations(),cached_tree,first,columns,width,
              cached_messages,cached_raw,work,report.node_class_cells))return false;
          if(options.bound_early_cut&&!add(report.bound_tiles,1,err))return false;
          for(uint64_t c=0;c<columns;++c){
            if(!work.take())return false;
            const auto* context=data_->context.row(first+c);const auto* cls=anchor->observations().class_info(first+c);
            if(!context||!cls||context->class_id!=first+c||context->representative_site!=cls->representative_site||
               context->weight!=cls->weight||context->reference!=cls->reference)
              return fail(err,errc::invalid_graph,first+c,"RS part cached bound context/class binding differs");
            auto best=none;
            for(unsigned state=0;state<4;++state){
              if(!work.take()||!add(report.right_cache_lookups,1,err))return false;
              uint64_t value{},sum{};
              if(left_cache){
                const auto before=report.work;const bool read=work.take();
                if(!add(left_cache->metrics_.work,report.work-before,err)||!read||!add(left_cache->metrics_.lookups,1,err))return false;
                value=cached_left->rows[size_t(first+c)].cost[state];
              }else if(!response(cached_messages[size_t(c)],state,value,err))return false;
              if(!rs_context_detail::sum_cost(value,right_cache[size_t(first+c)].cost[state],sum,err)||
                 !rs_context_detail::sum_cost(sum,context->incoming[state],sum,err))return false;
              if(sum<best)best=sum;
            }
            if(best==none)return fail(err,errc::invalid_graph,first+c,"RS part cached bound has no feasible state");
            uint64_t weighted{};
            if(!checked_mul(best,cls->weight,weighted)||!checked_add(total,weighted,total))
              return fail(err,errc::overflow,first+c,"RS part cached weighted bound overflows");
            if(options.bound_early_cut&&!add(report.bound_class_cells,1,err))return false;
          }
          first+=columns;
          if(options.bound_early_cut&&first<report.classes){
            if(!work.take()||!add(report.bound_checks,1,err))return false;
            // Each uint64 cost/weight is nonnegative. The checked weighted
            // subtotal plus zero for every remaining class is therefore an
            // admissible bound for this same ALL-class prefix domain. UB is
            // only the independent whole-seed/strict-incumbent score above.
            if(total>=upper){
              const auto skipped=report.classes-first,skipped_tiles=1+(skipped-1)/width;
              if(!add(report.bound_early_cuts,1,err)||!add(report.bound_skipped_classes,skipped,err)||
                 !add(report.bound_skipped_tiles,skipped_tiles,err))return false;
              return work.take(0);
            }
          }
        }
        return work.take(0);
      };
      const auto prefix_bound=[&](uint64_t left,uint64_t& total) noexcept {
        return bound_selected(current_partition,left,*anchor,query,limits,report,total,err);
      };
      for(uint64_t partition=0;partition<data_->partition_count;++partition){
        // The original p0 entry keeps its existing startup charge; entering
        // each additional partition adds one metered branch operation.
        if(!work.take(uint64_t(partition!=0))||!add(report.partition_branches,1,err))return false;
        part=data_->partition(partition);current_partition=partition;
        // The independently full-scored seed already covers this sole p0
        // identity. Other partitions' (0,0) entries are distinct displays.
        if(options.bnb&&!partition&&part->options[0].size()==1&&part->options[1].size()==1)continue;
        // Cached right minima belong only to this ordered partition. Refill
        // the same C rows before any bound in a subsequent partition.
        if(options.cache_right&&!prepare_right_cache())return false;
        for(uint64_t left=0;left<part->options[0].size();++left){
          if(!work.take()||!add(report.left_branches,1,err))return false;
          if(options.bnb){
            const auto before=report.work;uint64_t lower{};
            if(!add(report.bounds,1,err))return false;
            const bool bounded=options.cache_right?cached_prefix_bound(left,lower):prefix_bound(left,lower);
            if(!add(report.bound_work,report.work-before,err)||!bounded)return false;
            if(lower>=upper){
              if(!add(report.pruned_prefixes,1,err)||
                 !add(report.covered_derivations,part->options[1].size()-uint64_t(partition==0&&left==0),err))return false;
              continue;
            }
          }
          for(uint64_t right=0;right<part->options[1].size();++right){
            if(!partition&&!left&&!right)continue;
            if(!work.take()||!add(report.right_branches,1,err))return false;
            rs_part_display_metrics scored{};auto remaining=limits;remaining.work.max_work=limits.work.max_work-report.work;
            const bool exact=score_display(partition,left,right,query,remaining,scored,err);
            if(!consume(scored,report.score_work)||!exact)return false;
            if(!add(report.candidates_scored,1,err))return false;
            if(scored.contextual_total>=upper)continue;
            if(!add(report.provisional_gains,1,err))return false;
            rs_part_display_metrics verified{};bool valid{},accounted{};
            {
              rs_fold temporary{};remaining.work.max_work=limits.work.max_work-report.work;
              valid=materialize_display(partition,left,right,temporary,output,query,remaining,verified,err);
              accounted=consume(verified,report.incumbent_work);
            }
            // The exact possibly nonzero baseline must be restored BEFORE UB/UA.
            if(output.memory->current()!=report.output_baseline_bytes)
              return fail(err,errc::invalid_graph,0,"RS part provisional output did not restore its budget baseline");
            if(!add(report.temporary_restorations,1,err)||
               !add(report.incumbent_score_work,verified.verification.work,err)||
               !add(report.incumbent_materialized_nodes,verified.materialized_nodes,err)||
               !add(report.incumbent_materialized_clade_members,verified.materialized_clade_members,err)||
               !add(report.incumbent_topology_copy_bytes,verified.topology_copy_bytes,err))return false;
            uint64_t cells{};
            if(verified.verification.completed){
              if(!checked_mul(verified.verification.nodes,verified.verification.classes,cells))
                return fail(err,errc::overflow,0,"RS part verification cells overflow");
              if(!add(report.incumbent_node_class_cells,cells,err))return false;
            }
            if(!accounted||!valid)return false;
            if(verified.score!=scored.contextual_total)return fail(err,errc::invalid_graph,0,"RS part provisional TOTAL differs");
            if(!add(report.incumbents_verified,1,err))return false;
            upper=verified.score;upper_ua=verified.ua_score;selected_partition=partition;selected_left=left;selected_right=right;
          }
        }
      }
      return work.take(0);
    }();
    if(!searched)return false;
    uint64_t accounted{};
    if(!checked_add(report.candidates_scored,report.covered_derivations,accounted)||accounted!=report.derivations)
      return fail(err,errc::invalid_graph,accounted,"RS part search did not cover its exact declared domain");
    if(!owned){
      const auto* part=data_->partition(selected_partition);uint64_t local{},ordinal{};
      if(!part||selected_left>=part->options[0].size()||selected_right>=part->options[1].size())
        return fail(err,errc::invalid_graph,selected_partition,"RS part numeric selection choice is invalid");
      if(!checked_mul(selected_left,uint64_t(part->options[1].size()),local)||
         !checked_add(local,selected_right,local)||!checked_add(part->metrics.derivation_offset,local,ordinal))
        return fail(err,errc::overflow,selected_partition,"RS part numeric selection ordinal overflows");
      if(local>=part->metrics.derivations||ordinal>=report.derivations)
        return fail(err,errc::invalid_graph,ordinal,"RS part numeric selection ordinal is outside its domain");
      if(!work.take(0))return false;
      report.choices[0]=selected_left;report.choices[1]=selected_right;report.selected_derivation=ordinal;
      report.selected_partition=selected_partition;report.selected_partition_derivation=local;
      report.score=upper;report.ua_score=upper_ua;report.selected_identity=!selected_partition&&!selected_left&&!selected_right;
      report.improved=upper<report.baseline_total;
      *selection={selected_partition,{selected_left,selected_right},local,ordinal,upper,upper_ua,true,true};
      return true;
    }
    auto remaining=limits;remaining.work.max_work=limits.work.max_work-report.work;
    const bool emitted=materialize_display(selected_partition,selected_left,selected_right,*destination,output,query,remaining,report.final_display,err);
    if(!add(report.work,report.final_display.work,err)||!emitted||!work.take(0))return false;
    if(report.final_display.score!=upper||report.final_display.ua_score!=upper_ua)
      return fail(err,errc::invalid_graph,report.final_display.derivation,"RS part final TOTAL/UA differs from verified incumbent");
    report.choices[0]=selected_left;report.choices[1]=selected_right;report.selected_derivation=report.final_display.derivation;
    report.selected_partition=selected_partition;report.selected_partition_derivation=report.final_display.partition_derivation;
    report.score=upper;report.ua_score=upper_ua;report.selected_identity=!selected_partition&&!selected_left&&!selected_right;
    report.improved=upper<report.baseline_total;return true;
  }();
  report.status=completed?rs_status::complete:part_failure(err);
  report.completed=report.optimal=completed;report.verified=completed&&owned;
  report.cancelled=report.cancelled||report.final_display.cancelled;
  if(!completed){
    if(owned){destination->attempted_=true;rs_fold::release_backing(destination->storage_);destination->storage_=nullptr;}
    report.baseline_total=report.score=report.ua_score=0;report.selected_derivation=none;report.choices[0]=report.choices[1]=0;
    report.selected_partition=none;report.selected_partition_derivation=0;
    report.selected_identity=report.improved=false;
    report.identity_verification.completed=false;report.identity_verification.score=report.identity_verification.ua_score=0;
    if(report.identity_verification.prepared)report.identity_verification.status=report.status;
    report.final_display.completed=report.final_display.materialized=report.final_display.verified=false;
    report.final_display.contextual_total=report.final_display.score=report.final_display.ua_score=0;
    report.final_display.verification.completed=false;report.final_display.verification.score=report.final_display.verification.ua_score=0;
    if(report.final_display.verification.prepared)report.final_display.verification.status=report.status;
    report.final_display.status=report.status;
  }
  return completed;
}
} // namespace ogi_phylo
