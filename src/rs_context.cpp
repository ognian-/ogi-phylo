#include <ogi_phylo/rs_context.hpp>
#include "rs_fold_internal.hpp"
#include "rs_context_internal.hpp"
#include "rs_context_owner.hpp"
#include "rs_local_endpoint_context_internal.hpp"
#include <ogi/intrusive_ref_count.hpp>

namespace ogi_phylo {
using namespace rs_context_detail;
namespace {
constexpr uint64_t none=__UINT64_MAX__,infinity=rs_envelope_infinity;
rs_status failure_status(const error& err) noexcept {
  return err.code==errc::resource_limit?rs_status::incomplete:err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
}
struct optional_profile_charge {
  uint64_t& total;uint64_t& bucket;uint64_t before;
  optional_profile_charge(uint64_t& value,uint64_t& observed) noexcept
    :total{value},bucket{observed},before{value}{}
  ~optional_profile_charge(){bucket+=total-before;}
};
// Reuse only the already live sibling inside messages. G starts free at the
// original root, and crosses the same path edges as F exactly once. No other
// node/class response plane or source traversal is constructed here.
bool free_boundary_step(const fixed_tree& tree,uint64_t parent,uint64_t child,
    const buffer<message>& plane,uint64_t width,uint64_t column,cost_row& incoming,
    cost_row& outside,meter& work) noexcept {
  const auto& current=tree.nodes[size_t(parent)];
  for(unsigned t=0;t<4;++t){
    if(!work.take())return false;
    outside.cost[t]=incoming.cost[t];
    for(uint64_t s=0;s<current.child_count;++s){
      if(!work.take())return false;
      const auto sibling=tree.children[size_t(current.children_begin+s)];if(sibling==child)continue;
      const auto& value=plane[size_t(sibling*width+column)];uint64_t cost{};
      if(!sum_cost(value.minimum,uint64_t(!(value.states&(1u<<t))),cost,work.err)||
         !sum_cost(outside.cost[t],cost,outside.cost[t],work.err))return false;
    }
  }
  for(unsigned a=0;a<4;++a){incoming.cost[a]=infinity;
    for(unsigned t=0;t<4;++t){uint64_t cost{};
      if(!work.take()||!sum_cost(outside.cost[t],uint64_t(a!=t),cost,work.err))return false;
      if(cost<incoming.cost[a])incoming.cost[a]=cost;
    }
  }
  return true;
}
}
namespace rs_local_endpoint_detail {
context_profile::context_profile(memory_budget& memory) noexcept:memory_{&memory},rows_{memory}{}
context_profile::context_profile(context_profile&& source) noexcept
  :memory_{source.memory_},rows_{static_cast<buffer<cost_row>&&>(source.rows_)},
   work_{source.work_},copy_bytes_{source.copy_bytes_},attempted_{source.attempted_},ready_{source.ready_}{
  context_.data_.reset_adopt(source.context_.data_.release());
  context_.attempted_=source.context_.attempted_;
  source.context_.attempted_=source.attempted_=source.ready_=false;
  source.work_=source.copy_bytes_=0;source.rows_=buffer<cost_row>{*source.memory_};
}
context_profile& context_profile::operator=(context_profile&& source) noexcept {
  if(this!=&source){
    clear();memory_=source.memory_;rows_=static_cast<buffer<cost_row>&&>(source.rows_);
    context_.data_.reset_adopt(source.context_.data_.release());context_.attempted_=source.context_.attempted_;
    work_=source.work_;copy_bytes_=source.copy_bytes_;attempted_=source.attempted_;ready_=source.ready_;
    source.context_.attempted_=source.attempted_=source.ready_=false;
    source.work_=source.copy_bytes_=0;source.rows_=buffer<cost_row>{*source.memory_};
  }
  return *this;
}
bool context_profile::initialize(rs_context& context,const rs_fold& carrier,uint64_t cut,
    memory_budget& output,memory_budget& query,rs_context_limits limits,rs_context_metrics& report,error& err) noexcept {
  if(attempted_||memory_!=&output){report={};report.status=rs_status::invalid;
    return fail(err,errc::invalid_graph,cut,"RS endpoint profile needs a fresh owner on the context output provider");}
  return context.initialize_selected(carrier,cut,output,query,limits,report,err,nullptr,nullptr,
    nullptr,nullptr,nullptr,rs_context::profile_role::none,this);
}
bool context_profile::initialize_cached(rs_context& context,const rs_fold& carrier,uint64_t cut,
    const selected_context_view& selected,memory_budget& output,memory_budget& query,
    rs_context_limits limits,rs_context_metrics& report,error& err) noexcept {
  return context.initialize_cached(carrier,cut,selected,output,query,limits,report,err,*this);
}
bool context_profile::initialize_pair(rs_context& first,rs_context& second,const rs_fold& carrier,
    uint64_t first_cut,uint64_t second_cut,memory_budget& output,memory_budget& query,
    rs_context_limits limits,rs_context_metrics& first_report,rs_context_metrics& second_report,error& err,
    context_profile* first_capture,context_profile* second_capture) noexcept {
  return first.initialize_pair_selected(second,carrier,first_cut,second_cut,output,query,limits,
    first_report,second_report,err,first_capture,second_capture);
}
bool context_profile::usable() const noexcept {
  return ready_&&context_.usable()&&rows_.size()==context_.row_count();
}
bool context_profile::matches(const rs_context& context) const noexcept {
  return usable()&&context.usable()&&context_.data_.get()==context.data_.get();
}
uint64_t context_profile::row_count() const noexcept{return usable()?rows_.size():0;}
const cost_row* context_profile::row(uint64_t id) const noexcept {
  return usable()&&id<rows_.size()?&rows_[size_t(id)]:nullptr;
}
void context_profile::clear() noexcept {
  ready_=false;rows_=buffer<cost_row>{*memory_};context_.data_.clear();context_.attempted_=false;
  attempted_=false;work_=copy_bytes_=0;
}
} // namespace rs_local_endpoint_detail
struct rs_context::active_profile::state {
  profile_binding key{};rs_fold original{},sources[2]{};
  buffer<cost_row> rows;buffer<uint64_t> members;
  uint64_t forms{},captured{},replayed{};bool ready{},stage_complete{};
  explicit state(memory_budget& memory) noexcept:rows{memory,true},members{memory,true}{}
};
rs_context::active_profile::~active_profile(){release();}
bool rs_context::active_profile::ready() const noexcept{return data_&&data_->ready;}
void rs_context::active_profile::release() noexcept {
  if(data_){data_->~state();memory_->deallocate(data_);data_=nullptr;}
  charge_=0;
}
bool rs_context::active_profile::retire(error& err) noexcept {
  if(!data_)return true;
  if(!checked_add(retirements,1,retirements))return fail(err,errc::overflow,0,"RS active A retirement count overflows");
  release();return true;
}
bool rs_context::active_profile::commit(profile_role role,error& err) noexcept {
  if(!data_||!data_->stage_complete)return fail(err,errc::invalid_graph,0,"RS active A profile has no complete context/correspondence");
  if(role==profile_role::capture){
    if(data_->ready||data_->captured!=data_->rows.size())return fail(err,errc::invalid_graph,0,"RS active A capture is incomplete");
    if(!checked_add(fills,1,fills))return fail(err,errc::overflow,0,"RS active A fill count overflows");
    data_->ready=true;
  }else if(role==profile_role::replay){
    if(!data_->ready||data_->replayed!=data_->rows.size())return fail(err,errc::invalid_graph,0,"RS active A replay is incomplete");
    if(!checked_add(hits,1,hits))return fail(err,errc::overflow,0,"RS active A hit count overflows");
  }else return fail(err,errc::invalid_graph,0,"RS active A commit role is invalid");
  data_->stage_complete=false;return true;
}
bool rs_context::state_policy::try_retain(state* value) noexcept {
  return ogi::confined_ref_count_ops::try_retain(value->references);
}
void rs_context::state_policy::release(state* value) noexcept {
  if(ogi::confined_ref_count_ops::release_last(value->references)){
    auto* memory=value->memory;value->~state();memory->deallocate(value);
  }
}
rs_context::~rs_context()=default;
bool rs_context::share_ready_from(const rs_context& source,error& err) noexcept {
  if(attempted_)return fail(err,errc::invalid_graph,0,"RS context initialized twice");
  attempted_=true;
  if(!source.usable())return fail(err,errc::invalid_graph,0,"RS context sharing needs a complete immutable source");
  if(!data_.try_share_from(source.data_))return fail(err,errc::resource_limit,0,"RS context reference count exhausted");
  return true;
}
bool rs_context::usable() const noexcept{return data_&&data_->ready;}
uint64_t rs_context::row_count() const noexcept{return usable()?data_->rows.size():0;}
const rs_context_row* rs_context::row(uint64_t id) const noexcept{return usable()&&id<data_->rows.size()?&data_->rows[id]:nullptr;}
const rs_fold* rs_context::carrier_view(error& err) const noexcept {
  if(!usable()){fail(err,errc::invalid_graph,0,"RS context is not ready");return nullptr;}return &data_->carrier;
}
bool rs_context::inspect(rs_context_metrics& report,error& err) const noexcept {
  if(!usable())return fail(err,errc::invalid_graph,0,"RS context is not ready");
  report=data_->metrics;return true;
}
bool rs_context::initialize(const rs_fold& carrier,uint64_t cut,memory_budget& output,memory_budget& query,
    rs_context_limits limits,rs_context_metrics& report,error& err) noexcept {
  return initialize_selected(carrier,cut,output,query,limits,report,err,nullptr,nullptr);
}
bool rs_context::initialize_cached(const rs_fold& carrier,uint64_t cut,const selected_context_view& selected,
    memory_budget& output,memory_budget& query,rs_context_limits limits,rs_context_metrics& report,
    error& err,rs_local_endpoint_detail::context_profile& capture) noexcept {
  report={};report.cut=cut;
  if(attempted_||capture.attempted_||capture.memory_!=&output){report.status=rs_status::invalid;
    return fail(err,errc::invalid_graph,cut,"RS selected context needs fresh output owners");}
  attempted_=capture.attempted_=true;
  if(!carrier.usable()||!carrier.fixed_storage()||!selected.carrier||
      !selected.carrier->shares_backing(carrier)||!selected.cuts||!selected.rows||!selected.free_parent||
      selected.classes!=carrier.observations().class_count()){
    report.status=rs_status::invalid;return fail(err,errc::invalid_graph,cut,"RS selected context immutable support differs");}
  if(&output==&query||&output==carrier.storage_->memory_||&query==carrier.storage_->memory_||
     &output==carrier.storage_->observation_owner_->memory_||&query==carrier.storage_->observation_owner_->memory_){
    report.status=rs_status::invalid;return fail(err,errc::invalid_graph,cut,"RS selected context aliases its source provider");}
  const auto& observed=carrier.observations();report.classes=selected.classes;report.sites=observed.site_count();
  report.logical_leaves=observed.leaf_count();meter work{limits,report.work,report.cancelled,err};
  const auto completed=[&]() noexcept {
    if(!work.take()||!limits.tile_classes||limits.tile_classes>64||report.classes>limits.max_classes)
      return err.code!=errc::none?false:fail(err,errc::resource_limit,report.classes,"RS selected context limits are incomplete");
    if(cut>=carrier.node_count()||cut==carrier.root())return fail(err,errc::invalid_graph,cut,"RS selected context needs a proper cut");
    size_t ordinal=selected.count;
    for(size_t i=0;i<selected.count;++i){if(!work.take())return false;if(selected.cuts[i]==cut){
      if(ordinal!=selected.count)return fail(err,errc::invalid_graph,cut,"RS selected context cut is duplicated");
      ordinal=i;}}
    if(ordinal==selected.count)return fail(err,errc::invalid_graph,cut,"RS selected context cut is absent");
    uint64_t first{};if(!checked_mul(ordinal,report.classes,first)||first>__SIZE_MAX__||report.classes>__SIZE_MAX__-first)
      return fail(err,errc::overflow,cut,"RS selected context row span overflows");
    auto* allocation=output.allocate(sizeof(state),err);if(!allocation)return false;
    data_.reset_adopt(::new(allocation) state{output});
    report.part_leaves=carrier.node(cut)->clade.count;
    // Recheck the literal fixed parent and members under the exact pinned
    // backing. Fixed-parent binding is O(N), copies are O(part+C), and no
    // whole-tree/class traversal is repeated.
    for(uint64_t id=0;id<carrier.node_count();++id){if(!work.take())return false;
      const auto* node=carrier.node(id);if(!node)return fail(err,errc::invalid_graph,id,"RS selected context node is absent");
      ++report.carrier_forms;
      for(uint64_t p=0;p<node->partition_count;++p){if(!work.take())return false;
        const auto* partition=carrier.partition(node->partitions_begin+p);if(!partition)return fail(err,errc::invalid_graph,id,"RS selected partition is absent");
        for(uint64_t s=0;s<partition->slot_count;++s){if(!work.take())return false;
          const auto* slot=carrier.slot(partition->slots_begin+s);if(!slot)return fail(err,errc::invalid_graph,id,"RS selected slot is absent");
          for(uint64_t a=0;a<slot->alternative_count;++a){if(!work.take())return false;
            if(carrier.alternative(slot->alternatives_begin+a)==cut){
              if(report.parent!=none)return fail(err,errc::invalid_graph,cut,"RS selected cut has repeated parents");
              report.parent=id;}}}}
    }
    if(report.parent==none)return fail(err,errc::invalid_graph,cut,"RS selected cut has no parent");
    if(!data_->members.resize(size_t(report.part_leaves),err)||!data_->rows.resize(size_t(report.classes),err)||
       !capture.rows_.resize(size_t(report.classes),err))return false;
    auto clade=carrier.begin_clade(cut);uint64_t rank{};
    for(size_t i=0;i<data_->members.size();++i){
      if(!work.take()||!carrier.next_clade(clade,rank)){
        return err.code!=errc::none?false:fail(err,errc::invalid_graph,cut,"RS selected member stream is incomplete");
      }
      data_->members[i]=rank;output.note_copy(sizeof(uint64_t));}
    if(carrier.next_clade(clade,rank))return fail(err,errc::invalid_graph,cut,"RS selected member stream is excessive");
    uint64_t baseline{},free_total{};
    for(uint64_t c=0;c<report.classes;++c){if(!work.take())return false;
      const auto& row=selected.rows[size_t(first+c)];const auto& free=selected.free_parent[size_t(first+c)];
      const auto* cls=observed.class_info(c);
      if(!cls||row.class_id!=c||row.representative_site!=cls->representative_site||row.weight!=cls->weight||
         row.reference!=cls->reference||row.reference>3)return fail(err,errc::invalid_graph,c,"RS selected global class binding differs");
      uint64_t total=infinity,free_score=infinity;
      for(unsigned a=0;a<4;++a){uint64_t incoming=infinity,free_incoming=infinity;
        for(unsigned t=0;t<4;++t){if(!work.take())return false;uint64_t value{},free_value{};
          if(!sum_cost(row.outside[t],uint64_t(a!=t),value,err)||!sum_cost(free.cost[t],uint64_t(a!=t),free_value,err))return false;
          if(value<incoming)incoming=value;
          if(free_value<free_incoming)free_incoming=free_value;}
        if(incoming!=row.incoming[a])return fail(err,errc::invalid_graph,c,"RS selected incoming transform differs");
        uint64_t value{},free_value{};if(!sum_cost(row.identity_inside[a],incoming,value,err)||
          !sum_cost(row.identity_inside[a],free_incoming,free_value,err))return false;
        if(value<total)total=value;
        if(free_value<free_score)free_score=free_value;
      }
      uint64_t weighted{},free_weighted{};
      if(total==infinity||free_score==infinity||free_score>total||total-free_score>1||
         !checked_mul(total,row.weight,weighted)||!checked_mul(free_score,row.weight,free_weighted)||
         !checked_add(baseline,weighted,baseline)||!checked_add(free_total,free_weighted,free_total))
        return fail(err,errc::overflow,c,"RS selected contextual total overflows or is infeasible");
      data_->rows[size_t(c)]=row;capture.rows_[size_t(c)]=free;
      output.note_copy(sizeof(row)+sizeof(free));++report.classes_completed;
    }
    if(!work.take()||!data_->carrier.share_from(carrier,err)||!capture.context_.data_.try_share_from(data_))
      return err.code!=errc::none?false:fail(err,errc::resource_limit,cut,"RS selected context reference exhausted");
    capture.context_.attempted_=true;report.baseline_total=report.identity_total=baseline;report.baseline_ua=baseline-free_total;
    report.status=rs_status::ready;report.prepared=true;data_->ready=true;data_->metrics=report;
    capture.work_=report.work;capture.copy_bytes_=report.part_leaves*sizeof(uint64_t)+report.classes*(sizeof(rs_context_row)+sizeof(cost_row));
    capture.ready_=true;return true;
  }();
  if(!completed){report.status=failure_status(err);report.baseline_total=report.identity_total=report.baseline_ua=0;}
  return completed;
}
bool rs_context::initialize_selected(const rs_fold& carrier,uint64_t cut,memory_budget& output,memory_budget& query,
    rs_context_limits limits,rs_context_metrics& report,error& err,const rs_context* inside,
    rs_context_inside_reuse_metrics* reuse,const rs_context* auxiliary,active_profile* profile,
    const profile_binding* binding,profile_role role,rs_local_endpoint_detail::context_profile* capture) noexcept {
  report={};report.cut=cut;if(reuse)*reuse={};
  if(attempted_){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS context initialized twice");}
  attempted_=true;
  if(!carrier.usable()){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS context needs a ready carrier");}
  if(!carrier.fixed_storage()){report.status=rs_status::unsupported;return fail(err,errc::unsupported,0,"RS context needs a fixed carrier");}
  if(&output==&query||&output==carrier.storage_->memory_||&query==carrier.storage_->memory_||
     &output==carrier.storage_->observation_owner_->memory_||&query==carrier.storage_->observation_owner_->memory_){
    report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS context needs distinct output and private query budgets");}
  if(inside){
    if(!reuse||!inside->usable()){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS inside reuse needs a ready original context");}
    const auto& original=inside->data_->carrier;
    if(carrier.storage_->observation_owner_!=original.storage_->observation_owner_){
      report.status=rs_status::unsupported;return fail(err,errc::unsupported,0,"RS inside reuse needs the exact observation owner");
    }
    if(&query==inside->data_->memory||&output==original.storage_->memory_||&query==original.storage_->memory_||
       &output==original.storage_->observation_owner_->memory_||&query==original.storage_->observation_owner_->memory_){
      report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS inside reuse aliases original context/source budgets");
    }
  }
  const auto& observed=carrier.observations();report.classes=observed.class_count();report.sites=observed.site_count();
  report.logical_leaves=observed.leaf_count();meter work{limits,report.work,report.cancelled,err};
  uint64_t auxiliary_full=none,auxiliary_cut=none,auxiliary_early_work{},profile_full=none,profile_cut=none;
  const bool replay=profile&&role==profile_role::replay;
  const bool completed=[&]() noexcept {
    if(!work.take())return false;
    if(profile&&(!inside||!reuse||!binding))return fail(err,errc::invalid_graph,cut,"RS active A profile needs a primary original context");
    if(auxiliary){
      const auto before=report.work;
      const bool valid=[&]() noexcept {
        if(!work.take())return false;
        if(!inside||!reuse||!auxiliary->usable()||auxiliary==inside)
          return fail(err,errc::invalid_graph,0,"RS auxiliary inside needs a distinct ready original context");
        const auto& original=auxiliary->data_->carrier;
        if(!original.shares_backing(inside->data_->carrier)||
           carrier.storage_->observation_owner_!=original.storage_->observation_owner_)
          return fail(err,errc::unsupported,0,"RS auxiliary inside needs the same original and observation backing");
        if(&query==auxiliary->data_->memory||&output==original.storage_->memory_||&query==original.storage_->memory_||
           &output==original.storage_->observation_owner_->memory_||&query==original.storage_->observation_owner_->memory_)
          return fail(err,errc::invalid_graph,0,"RS auxiliary inside aliases original context/source budgets");
        return true;
      }();
      auxiliary_early_work=report.work-before;
      if(reuse)reuse->binding_work=auxiliary_early_work;
      if(!valid)return false;
    }
    if(!limits.tile_classes)return fail(err,errc::invalid_graph,0,"RS context tile width must be positive");
    if(report.classes>limits.max_classes)return fail(err,errc::resource_limit,report.classes,"RS context class limit reached");
    if(cut>=carrier.node_count())return fail(err,errc::invalid_graph,cut,"RS context cut is outside the fixed carrier");
    if(capture){
      if(capture->attempted_||capture->memory_!=&output)
        return fail(err,errc::invalid_graph,cut,"RS endpoint capture needs a fresh context-output profile");
      if(limits.tile_classes>64)
        return fail(err,errc::invalid_graph,limits.tile_classes,"RS endpoint capture tile exceeds its bounded width");
      capture->attempted_=true;
    }
    auto* allocation=output.allocate(sizeof(state),err);if(!allocation)return false;data_.reset_adopt(::new(allocation) state{output});
    fixed_tree tree{query};if(!prepare_tree(carrier,carrier.root(),cut,tree,work))return false;
    report.carrier_forms=tree.nodes.size();report.part_leaves=tree.members.size();
    if(inside){
      const auto before=report.work;uint64_t source_forms{};
      const bool bound=[&]() noexcept {
        if(!work.take())return false;
        const auto& original=inside->data_->carrier;
        if(cut==carrier.root()||carrier.node(cut)->logical_leaf!=none||
           inside->data_->members.size()!=tree.members.size()||inside->data_->rows.size()!=report.classes)
          return fail(err,errc::unsupported,cut,"RS inside reuse needs the same proper internal clade");
        for(size_t i=0;i<tree.members.size();++i){
          if(!work.take())return false;
          if(tree.members[i]!=inside->data_->members[i])return fail(err,errc::unsupported,cut,"RS inside reuse cut members differ");
        }
        struct nodes {uint64_t current{},original{};};buffer<nodes> pending{query,true};
        if(!pending.push({cut,inside->data_->metrics.cut},err))return false;
        query.note_copy(sizeof(nodes));
        while(!pending.empty()){
          if(!work.take())return false;
          const auto pair=pending[pending.size()-1];pending.pop();
          const auto* a=carrier.node(pair.current);const auto* b=original.node(pair.original);
          if(!a||!b)return fail(err,errc::invalid_graph,cut,"RS inside reuse source node is unavailable");
          if(!checked_add(source_forms,1,source_forms))return fail(err,errc::overflow,cut,"RS inside reuse form count overflows");
          if(a->logical_leaf!=none||b->logical_leaf!=none){
            if(a->logical_leaf!=b->logical_leaf||a->partition_count||b->partition_count)
              return fail(err,errc::unsupported,cut,"RS inside reuse ordered leaves differ");
            continue;
          }
          const auto* ap=carrier.partition(a->partitions_begin);const auto* bp=original.partition(b->partitions_begin);
          if(a->partition_count!=1||b->partition_count!=1||!ap||!bp||!ap->slot_count||ap->slot_count!=bp->slot_count)
            return fail(err,errc::unsupported,cut,"RS inside reuse ordered partition differs");
          for(uint64_t side=0;side<ap->slot_count;++side){
            if(!work.take())return false;
            const auto* as=carrier.slot(ap->slots_begin+side);const auto* bs=original.slot(bp->slots_begin+side);
            if(!as||!bs||as->alternative_count!=1||bs->alternative_count!=1)
              return fail(err,errc::unsupported,cut,"RS inside reuse ordered slots differ");
            const auto ac=carrier.alternative(as->alternatives_begin),bc=original.alternative(bs->alternatives_begin);
            if(ac>=pair.current||bc>=pair.original)return fail(err,errc::invalid_graph,cut,"RS inside reuse child order is invalid");
            if(!pending.push({ac,bc},err))return false;
            query.note_copy(sizeof(nodes));
          }
        }
        for(uint64_t c=0;c<report.classes;++c){
          if(!work.take())return false;
          const auto* cls=observed.class_info(c);const auto& row=inside->data_->rows[size_t(c)];
          if(!cls||row.class_id!=c||row.representative_site!=cls->representative_site||row.weight!=cls->weight||row.reference!=cls->reference)
            return fail(err,errc::invalid_graph,c,"RS inside reuse class layout differs");
        }
        return work.take(0);
      }();
      reuse->binding_work=report.work-before;
      if(auxiliary&&!checked_add(reuse->binding_work,auxiliary_early_work,reuse->binding_work))
        return fail(err,errc::overflow,cut,"RS auxiliary binding work overflows");
      if(!bound)return false;
      reuse->source_forms=source_forms;
      if(auxiliary){
        const auto auxiliary_before=report.work;uint64_t auxiliary_forms{};
        const bool bound_auxiliary=[&]() noexcept {
          if(!work.take())return false;
          const auto& original=auxiliary->data_->carrier;
          const auto original_cut=auxiliary->data_->metrics.cut;
          const auto* root=original.node(original_cut);
          if(!root||original_cut==original.root()||root->logical_leaf!=none||auxiliary->data_->members.empty()||
             auxiliary->data_->rows.size()!=report.classes)
            return fail(err,errc::unsupported,original_cut,"RS auxiliary inside needs a proper internal clade");
          size_t primary_member{},auxiliary_member{};
          while(primary_member<tree.members.size()&&auxiliary_member<auxiliary->data_->members.size()){
            if(!work.take())return false;
            const auto a=tree.members[primary_member],b=auxiliary->data_->members[auxiliary_member];
            if(a==b)return fail(err,errc::unsupported,cut,"RS auxiliary inside overlaps the selected clade");
            if(a<b)++primary_member;else ++auxiliary_member;
          }
          // Current form IDs may have changed during AB emission. Bind the
          // exact member set before comparing the complete ordered subtree.
          for(size_t id=0;id<tree.nodes.size();++id){
            if(!work.take())return false;
            const auto source=tree.nodes[id].source;const auto* node=carrier.node(source);
            if(!node)return fail(err,errc::invalid_graph,source,"RS auxiliary current node is unavailable");
            if(source==carrier.root()||node->logical_leaf!=none||node->clade.count!=auxiliary->data_->members.size())continue;
            auto members=carrier.begin_clade(source);uint64_t rank{};size_t member{};bool equal=true;
            while(carrier.next_clade(members,rank)){
              if(!work.take())return false;
              if(member>=auxiliary->data_->members.size()||rank!=auxiliary->data_->members[member])equal=false;
              ++member;
            }
            if(!equal||member!=auxiliary->data_->members.size())continue;
            if(auxiliary_full!=none)return fail(err,errc::invalid_graph,source,"RS auxiliary current clade is ambiguous");
            auxiliary_full=id;
          }
          if(auxiliary_full==none)return fail(err,errc::unsupported,original_cut,"RS auxiliary current clade is absent");
          struct nodes {uint64_t current{},original{};};buffer<nodes> pending{query,true};
          if(!pending.push({tree.nodes[size_t(auxiliary_full)].source,original_cut},err))return false;
          query.note_copy(sizeof(nodes));
          while(!pending.empty()){
            if(!work.take())return false;
            const auto pair=pending[pending.size()-1];pending.pop();
            const auto* a=carrier.node(pair.current);const auto* b=original.node(pair.original);
            if(!a||!b)return fail(err,errc::invalid_graph,original_cut,"RS auxiliary source node is unavailable");
            if(!checked_add(auxiliary_forms,1,auxiliary_forms))return fail(err,errc::overflow,original_cut,"RS auxiliary form count overflows");
            if(a->logical_leaf!=none||b->logical_leaf!=none){
              if(a->logical_leaf!=b->logical_leaf||a->partition_count||b->partition_count)
                return fail(err,errc::unsupported,original_cut,"RS auxiliary ordered leaves differ");
              continue;
            }
            const auto* ap=carrier.partition(a->partitions_begin);const auto* bp=original.partition(b->partitions_begin);
            if(a->partition_count!=1||b->partition_count!=1||!ap||!bp||!ap->slot_count||ap->slot_count!=bp->slot_count)
              return fail(err,errc::unsupported,original_cut,"RS auxiliary ordered partition differs");
            for(uint64_t side=0;side<ap->slot_count;++side){
              if(!work.take())return false;
              const auto* as=carrier.slot(ap->slots_begin+side);const auto* bs=original.slot(bp->slots_begin+side);
              if(!as||!bs||as->alternative_count!=1||bs->alternative_count!=1)
                return fail(err,errc::unsupported,original_cut,"RS auxiliary ordered slots differ");
              const auto ac=carrier.alternative(as->alternatives_begin),bc=original.alternative(bs->alternatives_begin);
              if(ac>=pair.current||bc>=pair.original)return fail(err,errc::invalid_graph,original_cut,"RS auxiliary child order is invalid");
              if(!pending.push({ac,bc},err))return false;
              query.note_copy(sizeof(nodes));
            }
          }
          for(uint64_t c=0;c<report.classes;++c){
            if(!work.take())return false;
            const auto* cls=observed.class_info(c);const auto& row=auxiliary->data_->rows[size_t(c)];
            if(!cls||row.class_id!=c||row.representative_site!=cls->representative_site||row.weight!=cls->weight||row.reference!=cls->reference)
              return fail(err,errc::invalid_graph,c,"RS auxiliary class layout differs");
          }
          return work.take(0);
        }();
        if(!checked_add(reuse->binding_work,report.work-auxiliary_before,reuse->binding_work))
          return fail(err,errc::overflow,cut,"RS auxiliary binding work overflows");
        if(!bound_auxiliary)return false;
        if(!checked_add(reuse->source_forms,auxiliary_forms,reuse->source_forms))
          return fail(err,errc::overflow,cut,"RS combined inside form count overflows");
      }
      if(profile){
        const auto before=report.work;
        const bool bound_profile=[&]() noexcept {
          if(!work.take())return false;
          if(!binding||!binding->family||!binding->original||!inside||!reuse||profile->memory_!=&query||
             !binding->group||role==profile_role::none||(replay&&auxiliary)||(!replay&&!auxiliary))
            return fail(err,errc::invalid_graph,cut,"RS active A profile request is invalid");
          const auto& original=*binding->original;
          if(!original.fixed_storage()||!original.shares_backing(inside->data_->carrier)||
             original.storage_->observation_owner_!=carrier.storage_->observation_owner_)
            return fail(err,errc::unsupported,cut,"RS active A original/class backing differs");
          for(unsigned side=0;side<2;++side){
            if(!work.take())return false;
            const auto* source=binding->sources[side];
            if(!source||!source->fixed_storage()||!source->node(binding->nodes[side]))
              return fail(err,errc::invalid_graph,side,"RS active A selected source is unavailable");
            if(&query==source->storage_->memory_||&output==source->storage_->memory_||
               &query==source->storage_->observation_owner_->memory_||&output==source->storage_->observation_owner_->memory_)
              return fail(err,errc::invalid_graph,side,"RS active A source aliases private budgets");
          }
          if(role==profile_role::capture){
            if(profile->populated())return fail(err,errc::invalid_graph,0,"RS active A capture owner is not empty");
            const auto* node=original.node(binding->cut);
            if(!node||binding->cut==original.root()||node->logical_leaf!=none||node->clade.count>__SIZE_MAX__)
              return fail(err,errc::unsupported,binding->cut,"RS active A original cut is invalid");
            const auto record_charge=[&](uint64_t start) noexcept {
              if(!checked_add(profile->charge_,query.current()-start,profile->charge_))
                return fail(err,errc::overflow,0,"RS active A charge overflows");
              if(profile->charge_>profile->peak_charge_bytes)profile->peak_charge_bytes=profile->charge_;
              return true;
            };
            auto start=query.current();auto* allocation=query.allocate(sizeof(active_profile::state),err);
            if(!allocation)return false;
            profile->data_=::new(allocation) active_profile::state{query};
            if(!record_charge(start))return false;
            auto& stored=*profile->data_;stored.key=*binding;
            stored.key.original=nullptr;stored.key.sources[0]=stored.key.sources[1]=nullptr;
            if(!stored.original.share_from(original,err))return false;
            for(unsigned side=0;side<2;++side)if(!stored.sources[side].share_from(*binding->sources[side],err))return false;
            start=query.current();const bool members=stored.members.resize(size_t(node->clade.count),err);
            if(!record_charge(start)||!members)return false;
            auto cursor=original.begin_clade(binding->cut);uint64_t rank{};size_t at{};
            while(original.next_clade(cursor,rank)){
              if(!work.take())return false;
              if(at>=stored.members.size()||rank>=report.logical_leaves||(at&&stored.members[at-1]>=rank))
                return fail(err,errc::invalid_graph,rank,"RS active A original members are invalid");
              stored.members[at++]=rank;query.note_copy(sizeof(uint64_t));
            }
            if(!at||at!=stored.members.size())return fail(err,errc::invalid_graph,binding->cut,"RS active A member count differs");
            uint64_t payload{};
            if(!checked_mul(report.classes,sizeof(cost_row),payload)||report.classes>__SIZE_MAX__||payload>__SIZE_MAX__)
              return fail(err,errc::overflow,0,"RS active A rows overflow");
            start=query.current();const bool rows=stored.rows.resize(size_t(report.classes),err);
            if(!record_charge(start)||!rows)return false;
            if(payload>profile->peak_payload_bytes)profile->peak_payload_bytes=payload;
          }else if(!profile->ready())return fail(err,errc::invalid_graph,0,"RS active A replay is not ready");
          auto& stored=*profile->data_;const auto& key=stored.key;
          if(key.family!=binding->family||key.cut!=binding->cut||key.group!=binding->group||key.partition!=binding->partition||
             key.choices[0]!=binding->choices[0]||key.choices[1]!=binding->choices[1]||
             !stored.original.shares_backing(original)||stored.rows.size()!=report.classes)
            return fail(err,errc::invalid_graph,0,"RS active A group/owner/class binding differs");
          for(unsigned side=0;side<2;++side){
            if(!work.take())return false;
            if(key.nodes[side]!=binding->nodes[side]||!stored.sources[side].shares_backing(*binding->sources[side]))
              return fail(err,errc::invalid_graph,side,"RS active A ordered source option differs");
          }
          stored.stage_complete=false;stored.replayed=0;
          const auto disjoint=[&](const buffer<uint64_t>& members) noexcept {
            size_t a{},b{};
            while(a<members.size()&&b<stored.members.size()){
              if(!work.take())return false;
              if(members[a]==stored.members[b])return fail(err,errc::unsupported,cut,"RS active A overlaps another boundary");
              if(members[a]<stored.members[b])++a;else ++b;
            }
            return true;
          };
          if(!disjoint(tree.members)||(auxiliary&&!disjoint(auxiliary->data_->members)))return false;
          for(size_t id=0;id<tree.nodes.size();++id){
            if(!work.take())return false;
            const auto source=tree.nodes[id].source;const auto* node=carrier.node(source);
            if(!node||source==carrier.root()||node->logical_leaf!=none||node->clade.count!=stored.members.size())continue;
            auto cursor=carrier.begin_clade(source);uint64_t rank{};size_t at{};bool equal=true;
            while(carrier.next_clade(cursor,rank)){
              if(!work.take())return false;
              if(at>=stored.members.size()||rank!=stored.members[at])equal=false;
              ++at;
            }
            if(!equal||at!=stored.members.size())continue;
            if(profile_full!=none)return fail(err,errc::invalid_graph,source,"RS active A cut is ambiguous");
            profile_full=id;
          }
          if(profile_full==none)return fail(err,errc::unsupported,binding->cut,"RS active A current cut is absent");
          buffer<uint64_t> actual_members{query,true};
          if(!fixed_members(tree,profile_full,actual_members,query,work))return false;
          if(actual_members.size()!=stored.members.size())return fail(err,errc::invalid_graph,binding->cut,"RS active A current member count differs");
          for(size_t i=0;i<actual_members.size();++i){
            if(!work.take())return false;
            if(actual_members[i]!=stored.members[i])return fail(err,errc::unsupported,binding->cut,"RS active A current members differ");
          }
          const auto current_root=tree.nodes[size_t(profile_full)].source;const auto* root=carrier.node(current_root);
          const auto* partition=root?carrier.partition(root->partitions_begin):nullptr;
          if(!root||root->partition_count!=1||!partition||partition->slot_count!=2)
            return fail(err,errc::unsupported,current_root,"RS active A root is not ordered binary");
          struct pair {uint64_t current{},original{};unsigned side{};};buffer<pair> pending{query,true};uint64_t forms=1;
          for(unsigned side=0;side<2;++side){
            if(!work.take())return false;
            const auto* slot=carrier.slot(partition->slots_begin+side);
            if(!slot||slot->alternative_count!=1)return fail(err,errc::unsupported,side,"RS active A root has choices");
            if(!pending.push({carrier.alternative(slot->alternatives_begin),key.nodes[side],side},err))return false;
            query.note_copy(sizeof(pair));
          }
          while(!pending.empty()){
            if(!work.take())return false;
            const auto at=pending[pending.size()-1];pending.pop();const auto& source=stored.sources[at.side];
            const auto* a=carrier.node(at.current);const auto* b=source.node(at.original);
            if(!a||!b)return fail(err,errc::invalid_graph,0,"RS active A shape node is absent");
            if(!checked_add(forms,1,forms))return fail(err,errc::overflow,0,"RS active A forms overflow");
            if(a->logical_leaf!=none||b->logical_leaf!=none){
              if(a->logical_leaf!=b->logical_leaf||a->partition_count||b->partition_count)
                return fail(err,errc::unsupported,0,"RS active A ordered leaves differ");
              continue;
            }
            const auto* ap=carrier.partition(a->partitions_begin);const auto* bp=source.partition(b->partitions_begin);
            if(a->partition_count!=1||b->partition_count!=1||!ap||!bp||ap->slot_count!=2||bp->slot_count!=2)
              return fail(err,errc::unsupported,0,"RS active A ordered partitions differ");
            for(unsigned side=0;side<2;++side){
              if(!work.take())return false;
              const auto* as=carrier.slot(ap->slots_begin+side);const auto* bs=source.slot(bp->slots_begin+side);
              if(!as||!bs||as->alternative_count!=1||bs->alternative_count!=1)
                return fail(err,errc::unsupported,0,"RS active A ordered slots differ");
              const auto ac=carrier.alternative(as->alternatives_begin),bc=source.alternative(bs->alternatives_begin);
              if(ac>=at.current||bc>=at.original)return fail(err,errc::invalid_graph,0,"RS active A child order is invalid");
              if(!pending.push({ac,bc,at.side},err))return false;
              query.note_copy(sizeof(pair));
            }
          }
          if(replay&&forms!=stored.forms)return fail(err,errc::invalid_graph,0,"RS active A form binding differs");
          stored.forms=forms;
          for(uint64_t c=0;c<report.classes;++c){
            if(!work.take())return false;
            const auto* a=observed.class_info(c);const auto* b=stored.original.observations().class_info(c);
            if(!a||!b||a->representative_site!=b->representative_site||a->weight!=b->weight||a->reference!=b->reference)
              return fail(err,errc::invalid_graph,c,"RS active A class layout differs");
          }
          if(replay){
            auxiliary_full=profile_full;
            if(!checked_add(reuse->source_forms,stored.forms,reuse->source_forms))return fail(err,errc::overflow,0,"RS active A reused forms overflow");
          }
          return work.take(0);
        }();
        if(!checked_add(profile->work,report.work-before,profile->work)||
           !checked_add(reuse->binding_work,report.work-before,reuse->binding_work))
          return fail(err,errc::overflow,0,"RS active A binding work overflows");
        if(!bound_profile)return false;
      }
      const bool pruned=[&]() noexcept {
        fixed_tree skeleton{query};buffer<uint64_t> remap{query,true};
        if(!remap.resize(tree.nodes.size(),err))return false;
        for(size_t id=0;id<tree.nodes.size();++id){
          if(!work.take())return false;
          const auto& source=tree.nodes[id];
          bool hidden=source.selected&&id!=tree.cut;
          if((auxiliary||replay)&&source.parent!=none){
            if(source.parent>=id)return fail(err,errc::invalid_graph,id,"RS auxiliary parent order is invalid");
            if(id!=auxiliary_full&&(source.parent==auxiliary_full||remap[size_t(source.parent)]==none))hidden=true;
          }
          if(hidden){remap[id]=none;continue;}
          remap[id]=skeleton.nodes.size();
          if(!skeleton.nodes.push({source.source,none,source.logical_leaf,0,0,source.selected},err))return false;
          query.note_copy(sizeof(fixed_node));
        }
        for(size_t id=0;id<tree.nodes.size();++id){
          if(!work.take())return false;
          if(remap[id]==none)continue;
          const auto& source=tree.nodes[id];auto& target=skeleton.nodes[size_t(remap[id])];
          if(source.parent!=none&&(source.parent>=remap.size()||remap[size_t(source.parent)]==none))
            return fail(err,errc::invalid_graph,id,"RS inside boundary parent mapping differs");
          target.parent=source.parent==none?none:remap[size_t(source.parent)];target.children_begin=skeleton.children.size();
          if(id!=tree.cut&&id!=auxiliary_full)for(uint64_t c=0;c<source.child_count;++c){
            if(!work.take())return false;
            const auto child=tree.children[size_t(source.children_begin+c)];
            if(child>=remap.size()||remap[size_t(child)]==none)
              return fail(err,errc::invalid_graph,id,"RS inside boundary child mapping differs");
            if(!skeleton.children.push(remap[size_t(child)],err))return false;
            query.note_copy(sizeof(uint64_t));
          }
          target.child_count=skeleton.children.size()-target.children_begin;
        }
        skeleton.cut=remap[size_t(tree.cut)];
        if(skeleton.cut==none)return fail(err,errc::invalid_graph,cut,"RS inside boundary cut mapping differs");
        if(auxiliary||replay){
          auxiliary_cut=remap[size_t(auxiliary_full)];
          if(auxiliary_cut==none||auxiliary_cut==skeleton.cut)
            return fail(err,errc::invalid_graph,cut,"RS auxiliary cut mapping differs");
        }
        if(profile){
          profile_cut=remap[size_t(profile_full)];
          if(profile_cut==none||profile_cut==skeleton.cut)
            return fail(err,errc::invalid_graph,cut,"RS active A cut mapping differs");
        }
        // Preserve full canonical member inventory, but retire the full
        // source records/remapping before the smaller class tile plane.
        tree.nodes=static_cast<buffer<fixed_node>&&>(skeleton.nodes);
        tree.children=static_cast<buffer<uint64_t>&&>(skeleton.children);tree.cut=skeleton.cut;
        return work.take(0);
      }();
      if(!pruned)return false;
      reuse->evaluated_forms=tree.nodes.size();
    }
    report.root_cut=tree.cut==0;
    const auto parent=tree.nodes[size_t(tree.cut)].parent;report.parent=parent==none?none:tree.nodes[size_t(parent)].source;
    if(!data_->members.resize(tree.members.size(),err))return false;
    for(size_t i=0;i<tree.members.size();++i){if(!work.take())return false;data_->members[i]=tree.members[i];}
    output.note_copy(tree.members.size()*sizeof(uint64_t));
    buffer<uint64_t> path{query,true};
    for(auto id=tree.cut;id!=none;id=tree.nodes[size_t(id)].parent){
      if(!work.take()||!path.push(id,err))return false;
      if(path.size()>tree.nodes.size())return fail(err,errc::invalid_graph,id,"RS context path contains a cycle");
    }
    const auto width=report.classes<limits.tile_classes?report.classes:limits.tile_classes;uint64_t cells{};
    if(!width)return fail(err,errc::invalid_graph,0,"RS context observation domain has no classes");
    if(!checked_mul(tree.nodes.size(),width,cells)||cells>__SIZE_MAX__||report.classes>__SIZE_MAX__||width>__SIZE_MAX__)
      return fail(err,errc::overflow,0,"RS context tile or row span overflows");
    buffer<message> plane{query,true};buffer<cost_row> selected{query,true};
    if(!plane.resize(size_t(cells),err)||!selected.resize(size_t(width),err)||!data_->rows.resize(size_t(report.classes),err))return false;
    if(capture){
      optional_profile_charge phase{report.work,capture->work_};uint64_t bytes{};
      if(!work.take())return false;
      if(!checked_mul(report.classes,sizeof(cost_row),bytes)||bytes>__SIZE_MAX__)
        return fail(err,errc::overflow,report.classes,"RS endpoint boundary row extent overflows");
      if(!capture->rows_.resize(size_t(report.classes),err))return false;
    }
    report.max_tile_classes=width;uint64_t baseline_total{},baseline_ua{},identity_total{};
    for(uint64_t first=0;first<report.classes;){
      if(!work.take())return false;
      ++report.tiles;const auto remaining=report.classes-first;const auto count=remaining<width?remaining:width;
      inside_profile_tile profile_tile{};
      if(profile){
        profile_tile.cut=profile_cut;
        if(replay)profile_tile.replay=&profile->data_->rows;else profile_tile.capture=&profile->data_->rows;
      }
      const bool loaded=profile?inside_active_profile_tile(carrier,observed,tree,*inside,auxiliary,auxiliary_cut,profile_tile,
        first,count,width,plane,selected,work,report.node_class_cells,reuse->classes_reused):
        auxiliary?inside_two_boundary_tile(carrier,observed,tree,*inside,auxiliary_cut,*auxiliary,
        first,count,width,plane,selected,work,report.node_class_cells,reuse->classes_reused):
        inside?inside_boundary_tile(carrier,observed,tree,*inside,first,count,width,plane,selected,
        work,report.node_class_cells,reuse->classes_reused):
        inside_tile(carrier,observed,tree,first,count,width,plane,selected,work,report.node_class_cells);
      if(profile){
        auto& stored=*profile->data_;uint64_t bytes{};
        if(!checked_add(profile->work,profile_tile.work,profile->work)||
           !checked_add(profile->capture_classes,profile_tile.captured,profile->capture_classes)||
           !checked_add(profile->replay_classes,profile_tile.replayed,profile->replay_classes)||
           !checked_add(stored.captured,profile_tile.captured,stored.captured)||
           !checked_add(stored.replayed,profile_tile.replayed,stored.replayed)||
           !checked_mul(profile_tile.captured,sizeof(cost_row),bytes))
          return fail(err,errc::overflow,first,"RS active A progress overflows");
        query.note_copy(bytes);
      }
      if(!loaded)return false;
      for(uint64_t column=0;column<count;++column){
        if(!work.take())return false;
        const auto class_id=first+column;const auto* cls=observed.class_info(class_id);
        if(!cls||cls->reference>3)return fail(err,errc::invalid_graph,class_id,"RS context class mapping is invalid");
        rs_context_row row{};row.class_id=class_id;row.representative_site=cls->representative_site;
        row.weight=cls->weight;row.reference=cls->reference;
        for(unsigned a=0;a<4;++a)row.identity_inside[a]=selected[size_t(column)].cost[a];
        const auto& root=plane[size_t(column)];const auto ua=uint64_t(!(root.states&(1u<<row.reference)));
        uint64_t baseline{};if(!sum_cost(root.minimum,ua,baseline,err))return false;
        cost_row free_incoming{},free_outside{};
        if(report.root_cut){
          for(unsigned a=0;a<4;++a){row.outside[a]=a==row.reference?0:infinity;row.incoming[a]=uint64_t(a!=row.reference);}
        }else{
          // H is the outside response conditioned at the current root. It
          // includes the incoming edge. Removing the path child adds only
          // sibling messages before transforming its cut edge exactly once.
          uint64_t incoming[4]{};for(unsigned a=0;a<4;++a)incoming[a]=uint64_t(a!=row.reference);
          for(size_t level=path.size()-1;level>0;--level){
            if(!work.take())return false;
            ++report.outside_steps;const auto parent_id=path[level],child_id=path[level-1];
            const auto& current=tree.nodes[size_t(parent_id)];uint64_t outside[4]{};
            for(unsigned t=0;t<4;++t){outside[t]=incoming[t];
              for(uint64_t s=0;s<current.child_count;++s){
                if(!work.take())return false;
                const auto sibling=tree.children[size_t(current.children_begin+s)];if(sibling==child_id)continue;
                const auto& value=plane[size_t(sibling*width+column)];uint64_t cost{};
                if(!sum_cost(value.minimum,uint64_t(!(value.states&(1u<<t))),cost,err)||
                   !sum_cost(outside[t],cost,outside[t],err))return false;
              }
            }
            for(unsigned a=0;a<4;++a){incoming[a]=infinity;
              for(unsigned t=0;t<4;++t){if(!work.take())return false;uint64_t cost{};
                if(!sum_cost(outside[t],uint64_t(a!=t),cost,err))return false;
                if(cost<incoming[a])incoming[a]=cost;
              }
            }
            if(level==1)for(unsigned a=0;a<4;++a){row.outside[a]=outside[a];row.incoming[a]=incoming[a];}
            if(capture){
              optional_profile_charge phase{report.work,capture->work_};
              if(!free_boundary_step(tree,parent_id,child_id,plane,width,column,free_incoming,free_outside,work))return false;
            }
          }
        }
        uint64_t identity=infinity;
        for(unsigned a=0;a<4;++a){if(!work.take())return false;uint64_t cost{};
          if(!sum_cost(row.identity_inside[a],row.incoming[a],cost,err))return false;
          if(cost<identity)identity=cost;
        }
        if(identity!=baseline)return fail(err,errc::invalid_graph,class_id,"RS context identity closure disagrees with carrier");
        if(capture){
          optional_profile_charge phase{report.work,capture->work_};uint64_t free_identity=infinity;
          for(unsigned a=0;a<4;++a){uint64_t cost{};
            if(!work.take()||!sum_cost(row.identity_inside[a],free_incoming.cost[a],cost,err))return false;
            if(cost<free_identity)free_identity=cost;
          }
          if(free_identity!=root.minimum||baseline<free_identity||baseline-free_identity!=ua)
            return fail(err,errc::invalid_graph,class_id,"RS endpoint free identity closure or reference UA differs");
          if(!work.take(4))return false;
          capture->rows_[size_t(class_id)]=free_outside;output.note_copy(sizeof(cost_row));
          capture->copy_bytes_+=sizeof(cost_row);
        }
        uint64_t weighted{},weighted_ua{},weighted_identity{};
        if(!checked_mul(baseline,row.weight,weighted)||!checked_mul(ua,row.weight,weighted_ua)||
           !checked_mul(identity,row.weight,weighted_identity)||!checked_add(baseline_total,weighted,baseline_total)||
           !checked_add(baseline_ua,weighted_ua,baseline_ua)||!checked_add(identity_total,weighted_identity,identity_total))
          return fail(err,errc::overflow,class_id,"RS context weighted identity cost overflows");
        data_->rows[size_t(class_id)]=row;output.note_copy(sizeof(row));++report.classes_completed;
      }
      first+=count;
    }
    if(!work.take(0)||!data_->carrier.share_from(carrier,err))return false;
    if(profile){
      auto& stored=*profile->data_;
      if((replay?stored.replayed:stored.captured)!=report.classes)
        return fail(err,errc::invalid_graph,cut,"RS active A context did not consume every class");
      stored.stage_complete=true;
    }
    report.baseline_total=baseline_total;report.baseline_ua=baseline_ua;report.identity_total=identity_total;
    if(capture){
      optional_profile_charge phase{report.work,capture->work_};
      if(!work.take())return false;
      if(!capture->context_.data_.try_share_from(data_))
        return fail(err,errc::resource_limit,cut,"RS endpoint context profile reference count exhausted");
      capture->context_.attempted_=true;output.note_copy(sizeof(rs_context*));capture->copy_bytes_+=sizeof(rs_context*);
    }
    return true;
  }();
  report.prepared=completed;report.status=completed?rs_status::ready:failure_status(err);
  if(completed){data_->metrics=report;data_->ready=true;if(reuse)reuse->completed=true;if(capture)capture->ready_=true;}return completed;
}
bool rs_context::initialize_pair_selected(rs_context& second,const rs_fold& carrier,uint64_t first_cut,uint64_t second_cut,
    memory_budget& output,memory_budget& query,rs_context_limits limits,rs_context_metrics& first_report,
    rs_context_metrics& second_report,error& err,rs_local_endpoint_detail::context_profile* first_capture,
    rs_local_endpoint_detail::context_profile* second_capture) noexcept {
  first_report={};second_report={};first_report.cut=first_cut;second_report.cut=second_cut;
  if(this==&second||&first_report==&second_report||attempted_||second.attempted_){
    first_report.status=second_report.status=rs_status::invalid;
    return fail(err,errc::invalid_graph,0,"RS paired contexts need two fresh distinct owners and reports");
  }
  if(first_capture&&first_capture==second_capture){
    first_report.status=second_report.status=rs_status::invalid;
    return fail(err,errc::invalid_graph,0,"RS paired endpoint profiles must be distinct");
  }
  attempted_=second.attempted_=true;
  uint64_t total_work{};bool cancelled{};meter work{limits,total_work,cancelled,err};
  rs_context* owners[]{this,&second};rs_context_metrics* reports[]{&first_report,&second_report};
  rs_local_endpoint_detail::context_profile* captures[]{first_capture,second_capture};
  const uint64_t cuts[]{first_cut,second_cut};
  const auto charge=[&](rs_context_metrics& report,uint64_t before) noexcept {
    if(!checked_add(report.work,total_work-before,report.work))
      return fail(err,errc::overflow,report.cut,"RS paired context phase work overflows");
    return true;
  };
  const bool completed=[&]() noexcept {
    // One cumulative meter; common compilation/inside work belongs to the
    // first report, while each cut owns its path/outside/closure row work.
    auto before=total_work;
    const bool compiled=[&]() noexcept {
      if(!work.take())return false;
      if(!carrier.fixed_storage())return fail(err,errc::unsupported,0,"RS paired contexts need a ready fixed carrier");
      if(&output==&query||&output==carrier.storage_->memory_||&query==carrier.storage_->memory_||
         &output==carrier.storage_->observation_owner_->memory_||&query==carrier.storage_->observation_owner_->memory_)
        return fail(err,errc::invalid_graph,0,"RS paired contexts need distinct output and private query budgets");
      const auto& observed=carrier.observations();
      for(unsigned side=0;side<2;++side){
        auto& report=*reports[side];report.classes=observed.class_count();report.sites=observed.site_count();
        report.logical_leaves=observed.leaf_count();
        const auto* node=carrier.node(cuts[side]);
        if(!node||cuts[side]==carrier.root()||node->logical_leaf!=none)
          return fail(err,errc::unsupported,cuts[side],"RS paired contexts need two proper internal cuts");
      }
      if(first_cut==second_cut)return fail(err,errc::unsupported,first_cut,"RS paired context cuts must be distinct");
      if(!limits.tile_classes||!observed.class_count())return fail(err,errc::invalid_graph,0,"RS paired context tile/class domain is empty");
      if(observed.class_count()>limits.max_classes)return fail(err,errc::resource_limit,observed.class_count(),"RS context class limit reached");
      if((first_capture||second_capture)&&limits.tile_classes>64)
        return fail(err,errc::invalid_graph,limits.tile_classes,"RS paired endpoint capture tile exceeds its bounded width");
      for(auto* capture:captures)if(capture){
        if(capture->attempted_||capture->memory_!=&output)
          return fail(err,errc::invalid_graph,0,"RS paired endpoint capture needs fresh context-output profiles");
      }
      for(auto* capture:captures)if(capture)capture->attempted_=true;
      for(auto* owner:owners){
        auto* allocation=output.allocate(sizeof(state),err);if(!allocation)return false;
        owner->data_.reset_adopt(::new(allocation) state{output});
      }
      return true;
    }();
    if(!charge(first_report,before)||!compiled)return false;
    const auto& observed=carrier.observations();fixed_tree tree{query};
    before=total_work;const bool built=prepare_tree(carrier,carrier.root(),first_cut,tree,work);
    if(!charge(first_report,before)||!built)return false;
    uint64_t local_cuts[]{tree.cut,none};buffer<uint64_t> other_members{query,true};
    buffer<uint64_t> paths[]{buffer<uint64_t>{query,true},buffer<uint64_t>{query,true}};
    for(unsigned side=0;side<2;++side){
      auto& report=*reports[side];before=total_work;
      const bool prepared=[&]() noexcept {
        if(!work.take())return false;
        if(side){
          for(size_t id=0;id<tree.nodes.size();++id){
            if(!work.take())return false;
            if(tree.nodes[id].source==second_cut)local_cuts[1]=id;
          }
          if(local_cuts[1]==none)return fail(err,errc::invalid_graph,second_cut,"RS paired context second cut is outside the carrier");
          if(!fixed_members(tree,local_cuts[1],other_members,query,work))return false;
          if(other_members.empty()||other_members.size()!=carrier.node(second_cut)->clade.count)
            return fail(err,errc::invalid_graph,second_cut,"RS paired context members disagree with the cut");
          size_t a{},b{};
          while(a<tree.members.size()&&b<other_members.size()){
            if(!work.take())return false;
            if(tree.members[a]==other_members[b])return fail(err,errc::unsupported,second_cut,"RS paired context cuts must be disjoint");
            if(tree.members[a]<other_members[b])++a;else ++b;
          }
        }
        const auto& members=side?other_members:tree.members;
        report.carrier_forms=tree.nodes.size();report.part_leaves=members.size();report.root_cut=false;
        const auto parent=tree.nodes[size_t(local_cuts[side])].parent;
        if(parent==none)return fail(err,errc::invalid_graph,cuts[side],"RS paired proper cut has no parent");
        report.parent=tree.nodes[size_t(parent)].source;
        auto& stored=*owners[side]->data_;
        if(!stored.members.resize(members.size(),err))return false;
        for(size_t i=0;i<members.size();++i){if(!work.take())return false;stored.members[i]=members[i];}
        output.note_copy(members.size()*sizeof(uint64_t));
        for(auto id=local_cuts[side];id!=none;id=tree.nodes[size_t(id)].parent){
          if(!work.take()||!paths[side].push(id,err))return false;
          query.note_copy(sizeof(uint64_t));
          if(paths[side].size()>tree.nodes.size())return fail(err,errc::invalid_graph,id,"RS paired context path contains a cycle");
        }
        return work.take(0);
      }();
      if(!charge(report,before)||!prepared)return false;
    }
    const auto classes=observed.class_count(),width=classes<limits.tile_classes?classes:limits.tile_classes;
    uint64_t cells{};buffer<message> plane{query,true};buffer<cost_row> selected[]{buffer<cost_row>{query,true},buffer<cost_row>{query,true}};
    before=total_work;
    const bool allocated=[&]() noexcept {
      if(!checked_mul(tree.nodes.size(),width,cells)||cells>__SIZE_MAX__||classes>__SIZE_MAX__||width>__SIZE_MAX__)
        return fail(err,errc::overflow,0,"RS paired context tile or row span overflows");
      if(!plane.resize(size_t(cells),err))return false;
      for(unsigned side=0;side<2;++side){
        if(!selected[side].resize(size_t(width),err)||!owners[side]->data_->rows.resize(size_t(classes),err))return false;
        if(auto* capture=captures[side]){
          optional_profile_charge phase{total_work,capture->work_};uint64_t bytes{};
          if(!work.take())return false;
          if(!checked_mul(classes,sizeof(cost_row),bytes)||bytes>__SIZE_MAX__)
            return fail(err,errc::overflow,classes,"RS paired endpoint boundary row extent overflows");
          if(!capture->rows_.resize(size_t(classes),err))return false;
        }
        reports[side]->max_tile_classes=width;
      }
      return true;
    }();
    if(!charge(first_report,before)||!allocated)return false;
    uint64_t totals[2]{},uas[2]{},identities[2]{};
    for(uint64_t first=0;first<classes;){
      const auto remaining=classes-first,count=remaining<width?remaining:width;before=total_work;uint64_t second_rows{};
      const bool loaded=[&]() noexcept {
        if(!work.take())return false;
        ++first_report.tiles;
        return inside_pair_tile(carrier,observed,tree,local_cuts[1],first,count,width,plane,selected[0],selected[1],
          work,first_report.node_class_cells,second_rows);
      }();
      uint64_t copied{};
      if(!checked_mul(second_rows,sizeof(cost_row),copied)){
        if(!charge(first_report,before))return false;
        return fail(err,errc::overflow,first,"RS paired raw copy bytes overflow");
      }
      query.note_copy(copied);
      if(!charge(first_report,before)||!loaded)return false;
      for(unsigned side=0;side<2;++side){
        auto& report=*reports[side];auto* capture=captures[side];before=total_work;
        const bool written=[&]() noexcept {
          if(side){
            if(!work.take())return false;
            ++report.tiles;
          }
          for(uint64_t column=0;column<count;++column){
            if(!work.take())return false;
            const auto class_id=first+column;const auto* cls=observed.class_info(class_id);
            if(!cls||cls->reference>3)return fail(err,errc::invalid_graph,class_id,"RS context class mapping is invalid");
            rs_context_row row{};row.class_id=class_id;row.representative_site=cls->representative_site;
            row.weight=cls->weight;row.reference=cls->reference;
            for(unsigned a=0;a<4;++a)row.identity_inside[a]=selected[side][size_t(column)].cost[a];
            const auto& root=plane[size_t(column)];const auto ua=uint64_t(!(root.states&(1u<<row.reference)));
            uint64_t baseline{};if(!sum_cost(root.minimum,ua,baseline,err))return false;
            cost_row free_incoming{},free_outside{};
            uint64_t incoming[4]{};for(unsigned a=0;a<4;++a)incoming[a]=uint64_t(a!=row.reference);
            const auto& path=paths[side];
            for(size_t level=path.size()-1;level>0;--level){
              if(!work.take())return false;
              ++report.outside_steps;const auto parent_id=path[level],child_id=path[level-1];
              const auto& current=tree.nodes[size_t(parent_id)];uint64_t outside[4]{};
              for(unsigned t=0;t<4;++t){outside[t]=incoming[t];
                for(uint64_t s=0;s<current.child_count;++s){
                  if(!work.take())return false;
                  const auto sibling=tree.children[size_t(current.children_begin+s)];if(sibling==child_id)continue;
                  const auto& value=plane[size_t(sibling*width+column)];uint64_t cost{};
                  if(!sum_cost(value.minimum,uint64_t(!(value.states&(1u<<t))),cost,err)||
                     !sum_cost(outside[t],cost,outside[t],err))return false;
                }
              }
              for(unsigned a=0;a<4;++a){incoming[a]=infinity;
                for(unsigned t=0;t<4;++t){if(!work.take())return false;uint64_t cost{};
                  if(!sum_cost(outside[t],uint64_t(a!=t),cost,err))return false;
                  if(cost<incoming[a])incoming[a]=cost;
                }
              }
              if(level==1)for(unsigned a=0;a<4;++a){row.outside[a]=outside[a];row.incoming[a]=incoming[a];}
              if(capture){
                optional_profile_charge phase{total_work,capture->work_};
                if(!free_boundary_step(tree,parent_id,child_id,plane,width,column,free_incoming,free_outside,work))return false;
              }
            }
            uint64_t identity=infinity;
            for(unsigned a=0;a<4;++a){if(!work.take())return false;uint64_t cost{};
              if(!sum_cost(row.identity_inside[a],row.incoming[a],cost,err))return false;
              if(cost<identity)identity=cost;
            }
            if(identity!=baseline)return fail(err,errc::invalid_graph,class_id,"RS context identity closure disagrees with carrier");
            if(capture){
              optional_profile_charge phase{total_work,capture->work_};uint64_t free_identity=infinity;
              for(unsigned a=0;a<4;++a){uint64_t cost{};
                if(!work.take()||!sum_cost(row.identity_inside[a],free_incoming.cost[a],cost,err))return false;
                if(cost<free_identity)free_identity=cost;
              }
              if(free_identity!=root.minimum||baseline<free_identity||baseline-free_identity!=ua)
                return fail(err,errc::invalid_graph,class_id,"RS paired endpoint free closure or reference UA differs");
              if(!work.take(4))return false;
              capture->rows_[size_t(class_id)]=free_outside;output.note_copy(sizeof(cost_row));
              capture->copy_bytes_+=sizeof(cost_row);
            }
            uint64_t weighted{},weighted_ua{},weighted_identity{};
            if(!checked_mul(baseline,row.weight,weighted)||!checked_mul(ua,row.weight,weighted_ua)||
               !checked_mul(identity,row.weight,weighted_identity)||!checked_add(totals[side],weighted,totals[side])||
               !checked_add(uas[side],weighted_ua,uas[side])||!checked_add(identities[side],weighted_identity,identities[side]))
              return fail(err,errc::overflow,class_id,"RS context weighted identity cost overflows");
            owners[side]->data_->rows[size_t(class_id)]=row;output.note_copy(sizeof(row));++report.classes_completed;
          }
          return work.take(0);
        }();
        if(!charge(report,before)||!written)return false;
      }
      first+=count;
    }
    for(unsigned side=0;side<2;++side){
      before=total_work;bool pinned=work.take(0)&&owners[side]->data_->carrier.share_from(carrier,err);
      if(pinned&&captures[side]){
        auto* capture=captures[side];optional_profile_charge phase{total_work,capture->work_};
        pinned=work.take()&&capture->context_.data_.try_share_from(owners[side]->data_);
        if(!pinned&&err.code==errc::none)fail(err,errc::resource_limit,cuts[side],"RS paired endpoint profile reference count exhausted");
        if(pinned){capture->context_.attempted_=true;output.note_copy(sizeof(rs_context*));capture->copy_bytes_+=sizeof(rs_context*);}
      }
      if(!charge(*reports[side],before)||!pinned)return false;
    }
    for(unsigned side=0;side<2;++side){reports[side]->baseline_total=totals[side];reports[side]->baseline_ua=uas[side];reports[side]->identity_total=identities[side];}
    return true;
  }();
  for(unsigned side=0;side<2;++side){
    auto& report=*reports[side];report.cancelled=cancelled;report.prepared=completed;
    report.status=completed?rs_status::ready:failure_status(err);
    if(completed){owners[side]->data_->metrics=report;owners[side]->data_->ready=true;if(captures[side])captures[side]->ready_=true;}
  }
  return completed;
}
bool rs_context::adopt_pair_context(rs_context& source,const rs_fold& carrier,uint64_t cut,memory_budget& output,error& err) noexcept {
  if(this==&source||attempted_||data_||!source.usable()||!carrier.fixed_storage())
    return fail(err,errc::invalid_graph,cut,"RS paired context transfer needs fresh destination and ready owners");
  const auto& stored=*source.data_;
  if(stored.memory!=&output||stored.metrics.cut!=cut||!stored.carrier.shares_backing(carrier)||
     stored.carrier.storage_->observation_owner_!=carrier.storage_->observation_owner_||
     !stored.metrics.prepared||stored.metrics.classes_completed!=carrier.observations().class_count()||
     stored.rows.size()!=carrier.observations().class_count()||stored.metrics.sites!=carrier.observations().site_count()||
     stored.metrics.logical_leaves!=carrier.observations().leaf_count())
    return fail(err,errc::invalid_graph,cut,"RS paired context transfer cut/carrier/class/budget differs");
  attempted_=true;data_.reset_adopt(source.data_.release());
  return true;
}
bool rs_context::score_fixed_candidate(const rs_fold& candidate,uint64_t cut,memory_budget& query,
    rs_context_limits limits,rs_context_score_metrics& report,error& err) const noexcept {
  report={};report.candidate_cut=cut;
  if(!usable()||!candidate.usable()){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS contextual score needs ready context and candidate");}
  if(!candidate.fixed_storage()){report.status=rs_status::unsupported;return fail(err,errc::unsupported,0,"RS contextual score needs a fixed candidate");}
  const auto& carrier=data_->carrier;
  if(&query==data_->memory||&query==carrier.storage_->memory_||&query==carrier.storage_->observation_owner_->memory_||
     &query==candidate.storage_->memory_||&query==candidate.storage_->observation_owner_->memory_){
    report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS contextual score needs private query storage");}
  report.classes=data_->rows.size();meter work{limits,report.work,report.cancelled,err};
  const bool completed=[&]() noexcept {
    if(!work.take())return false;
    if(!limits.tile_classes)return fail(err,errc::invalid_graph,0,"RS contextual score tile width must be positive");
    if(report.classes>limits.max_classes)return fail(err,errc::resource_limit,report.classes,"RS contextual score class limit reached");
    if(cut>=candidate.node_count())return fail(err,errc::invalid_graph,cut,"RS candidate cut is outside its fixed fold");
    const rs_limits compatibility_limits{limits.work.max_work-report.work};
    const auto compatible=carrier.compatible_with(candidate,query,compatibility_limits,report.compatibility,err);
    report.work+=report.compatibility.work;
    if(limits.cancellation.stop_requested())report.cancelled=true;
    if(!compatible||!work.take(0))return false;
    if(!report.compatibility.compatible)return fail(err,errc::unsupported,cut,"RS candidate observation domain differs from carrier");
    // Compile only this candidate part. The whole candidate outside is never
    // scored, and class IDs/representatives stay those of the pinned carrier.
    fixed_tree part{query};if(!prepare_tree(candidate,cut,cut,part,work))return false;
    report.part_forms=part.nodes.size();
    if(part.members.size()!=data_->members.size())return fail(err,errc::unsupported,cut,"RS candidate cut has a different logical clade");
    for(size_t i=0;i<part.members.size();++i){if(!work.take())return false;
      if(part.members[i]!=data_->members[i])return fail(err,errc::unsupported,cut,"RS candidate cut has a different logical clade");}
    const auto width=report.classes<limits.tile_classes?report.classes:limits.tile_classes;uint64_t cells{};
    if(!width||!checked_mul(part.nodes.size(),width,cells)||cells>__SIZE_MAX__||width>__SIZE_MAX__)
      return fail(err,errc::overflow,0,"RS contextual score tile span overflows");
    buffer<message> plane{query,true};buffer<cost_row> selected{query,true};
    if(!plane.resize(size_t(cells),err)||!selected.resize(size_t(width),err))return false;
    report.max_tile_classes=width;uint64_t contextual_total{};
    for(uint64_t first=0;first<report.classes;){
      if(!work.take())return false;
      ++report.tiles;const auto remaining=report.classes-first;const auto count=remaining<width?remaining:width;
      if(!inside_tile(candidate,carrier.observations(),part,first,count,width,plane,selected,work,report.node_class_cells))return false;
      for(uint64_t column=0;column<count;++column){
        const auto class_id=first+column;const auto& row=data_->rows[size_t(class_id)];uint64_t best=infinity;
        for(unsigned a=0;a<4;++a){if(!work.take())return false;uint64_t cost{};
          if(!sum_cost(selected[size_t(column)].cost[a],row.incoming[a],cost,err))return false;
          if(cost<best)best=cost;
        }
        if(best==infinity)return fail(err,errc::invalid_graph,class_id,"RS candidate has no feasible contextual state");
        uint64_t weighted{};if(!checked_mul(best,row.weight,weighted)||!checked_add(contextual_total,weighted,contextual_total))
          return fail(err,errc::overflow,class_id,"RS contextual weighted score overflows");
        ++report.classes_completed;
      }
      first+=count;
    }
    if(!work.take(0))return false;
    report.contextual_total=contextual_total;return true;
  }();
  report.completed=completed;report.status=completed?rs_status::complete:failure_status(err);return completed;
}
} // namespace ogi_phylo
