#include <ogi_phylo/rs_checkpoint.hpp>
#include <ogi_phylo/input.hpp>
#include <ogi/type_traits.hpp>
#include "rs_fold_internal.hpp"
#include "rs_fold_checkpoint_internal.hpp"
#include "native_writer_internal.hpp"
#include "owned_native_file_internal.hpp"

namespace ogi_phylo {
namespace {
uint64_t checkpoint_varint(uint64_t value) noexcept {uint64_t size=1;while(value>127){value>>=7;++size;}return size;}
uint64_t checkpoint_scalar(uint64_t value) noexcept {return 1+checkpoint_varint(value);}
unsigned mask_size(uint8_t mask) noexcept {return unsigned(ogi::popcount(unsigned(mask)));}
}
bool rs_fold::initialize_checkpoint(const graph& source,const load_options& options,
    rs_normalization saved,rs_limits limits,rs_fold_metrics& report,error& err) noexcept {
  report={};report.normalization=saved;
  if(attempted_){report.status=rs_status::invalid;
    return fail(err,errc::invalid_graph,0,"RS checkpoint fold initialized twice");}
  const auto reject=[&](errc code,uint64_t at,const char* message) noexcept {
    attempted_=true;report.status=code==errc::resource_limit?rs_status::incomplete:
      code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
    return fail(err,code,at,message);
  };
  if(saved!=rs_normalization::lexical_left_comb&&saved!=rs_normalization::input_order_left_comb&&
     saved!=rs_normalization::explicit_binary)
    return reject(errc::unsupported,0,"RS checkpoint normalization provenance is unsupported");
  if(!source.finalized||!source.memory||source.format!=source_format::native||
     source.nodes.size()<2||source.root>=source.nodes.size())
    return reject(errc::invalid_graph,0,"RS checkpoint needs a finalized native tree");
  if(source.nodes.size()>options.max_nodes||source.edges.size()>options.max_edges)
    return reject(errc::resource_limit,0,"RS checkpoint tree exceeds graph limits");
  const auto& ua=source.nodes[source.root];
  if(ua.kind!=node_kind::ua||ua.incoming_count||ua.outgoing_count!=1||
     source.edges.size()!=source.nodes.size()-1)
    return reject(errc::unsupported,source.root,"RS checkpoint needs one reference UA and a fixed tree");
  for(uint64_t i=0;i<source.nodes.size();++i){
    if(report.work==limits.max_work)
      return reject(errc::resource_limit,report.work,"RS checkpoint topology work limit reached");
    ++report.work;
    const auto& input=source.nodes[i];
    if(i==source.root)continue;
    if(input.kind==node_kind::ua||input.incoming_count!=1)
      return reject(errc::unsupported,i,"RS checkpoint needs one incoming edge per tree node");
    if(input.outgoing_count){
      if(input.outgoing_count!=2||input.sample_count||input.compat_sample_present)
        return reject(errc::unsupported,i,"RS checkpoint descendants must be resolved binary nodes");
    }else if((input.sample_count?input.sample_count:uint64_t(input.compat_sample_present))!=1)
      return reject(errc::unsupported,i,"RS checkpoint terminals need one complete logical name");
  }
  const auto structural_work=report.work;
  // Wire child order is the resolved topology; the saved tag describes its
  // construction history and must not cause lexical reordering on restore.
  const bool initialized=initialize(source,options,rs_normalization::input_order_left_comb,
    {limits.max_work-structural_work},report,err);
  report.work+=structural_work;report.normalization=saved;
  if(!initialized)return false;
  // Ordinary initialization has now validated observations, adjacency and the
  // reference boundary. These input shapes cannot require combing, contraction
  // or terminal expansion, so provenance restoration changes no topology.
  if(storage_->nodes_.size()!=source.nodes.size()-1){
    storage_->ready_=false;report.prepared=false;report.status=rs_status::invalid;
    return fail(err,errc::invalid_graph,0,"RS checkpoint changed its resolved binary topology size");
  }
  storage_->metrics_=report;return true;
}
bool rs_fold::share_checkpoint_observations(const rs_fold& carrier,memory_budget& query,
    const rs_checkpoint_limits& limits,uint64_t& work,bool& cancelled,error& err) noexcept {
  if(!fixed_storage()||!carrier.fixed_storage()||storage_.get()==carrier.storage_.get()||
     storage_->references_!=1||storage_->observation_owner_!=storage_.get()||
     storage_->parents_[0]||storage_->parents_[1]||storage_->depth_)
    return fail(err,errc::invalid_graph,0,"RS restored donor observation sharing needs a private fixed owner");
  auto* shared=carrier.storage_->observation_owner_;
  if(!shared||!shared->ready_||shared->union_root_||shared->observation_owner_!=shared)
    return fail(err,errc::invalid_graph,0,"RS restored carrier observation backing is unavailable");
  const auto take=[&](uint64_t count=1) noexcept {
    if(limits.cancellation.stop_requested()){
      cancelled=true;return fail(err,errc::resource_limit,work,"RS restored observation sharing cancelled");
    }
    if(work>limits.work.max_work||count>limits.work.max_work-work)
      return fail(err,errc::resource_limit,work,"RS restored observation sharing work limit reached");
    work+=count;return true;
  };
  if(!take(0))return false;
  rs_compat_metrics equality{};
  const bool compared=compatible_with(carrier,query,{limits.work.max_work-work},equality,err);
  if(!checked_add(work,equality.work,work))
    return fail(err,errc::overflow,0,"RS restored observation comparison work overflows");
  if(!compared||!take(0))return false;
  if(!equality.compatible)
    return fail(err,errc::invalid_graph,0,"RS restored donor observations differ from its carrier");
  const auto& local=storage_->observations_;const auto& common=shared->observations_;
  const auto& local_map=storage_->canonical_to_observation_;
  const auto& common_map=shared->canonical_to_observation_;
  if(local_map.size()!=common_map.size()||local.site_classes_.size()!=common.site_classes_.size()||
     local.classes_.size()!=common.classes_.size())
    return fail(err,errc::invalid_graph,0,"RS restored observation index spans differ");
  // Semantic equality alone is insufficient for numeric rows keyed by global
  // class ID. Hashes are owner-private diagnostics; exact class/site identities
  // and weights must remain unchanged when the backing changes.
  for(size_t id=0;id<local.classes_.size();++id){
    if(!take())return false;
    const auto& a=local.classes_[id];const auto& b=common.classes_[id];
    if(a.representative_site!=b.representative_site||a.weight!=b.weight||a.reference!=b.reference)
      return fail(err,errc::invalid_graph,id,"RS restored observation class identity differs");
  }
  for(size_t site=0;site<local.site_classes_.size();++site){
    if(!take())return false;
    if(local.site_classes_[site]!=common.site_classes_[site])
      return fail(err,errc::invalid_graph,site,"RS restored observation site class differs");
  }
  // Each fold form's logical_leaf is a canonical full-name rank, not a raw
  // observation-tree node ID. Equality above checked every rank's full name
  // and masks. Future lookups must use COMMON's rank-to-observation map;
  // retaining LOCAL's map would silently select different names/payloads when
  // the two native trees enumerate leaves differently.
  for(size_t rank=0;rank<local_map.size();++rank){
    if(!take())return false;
    if(local_map[rank]>=local.leaves_.size()||common_map[rank]>=common.leaves_.size())
      return fail(err,errc::invalid_graph,rank,"RS restored canonical observation rank is invalid");
  }
  for(size_t id=0;id<storage_->nodes_.size();++id){
    if(!take())return false;
    const auto rank=storage_->nodes_[id].logical_leaf;
    if(rank!=__UINT64_MAX__&&rank>=common_map.size())
      return fail(err,errc::invalid_graph,id,"RS restored donor form has an invalid logical rank");
  }
  if(shared->references_==__UINT64_MAX__)
    return fail(err,errc::overflow,0,"RS restored observation reference count overflows");
  if(!take(0))return false;
  // No fallible operation follows this private exchange. The donor keeps its
  // exact topology, form IDs, child order, normalization and clade records.
  // Retiring the duplicate before the next source bounds constructor overlap.
  if(!backing_policy::try_retain(shared))
    return fail(err,errc::overflow,0,"RS restored observation reference count overflows");
  storage_->parents_[0].reset_adopt(shared);storage_->observation_owner_=shared;
  storage_->depth_=1;storage_->metrics_.direct_parents=1;storage_->metrics_.parent_depth=1;
  storage_->metrics_.observations=shared->metrics_.observations;
  storage_->observations_.~rs_tree();::new(&storage_->observations_) rs_tree{};
  storage_->canonical_to_observation_=buffer<uint64_t>{};
  return true;
}
bool rs_fold::checkpoint_native(const char* path,rs_checkpoint_budgets budgets,rs_checkpoint_limits limits,
    rs_checkpoint_metrics& report,error& err) const noexcept {
  return checkpoint_native_impl(path,budgets,limits,report,err,nullptr);
}
bool rs_fold::checkpoint_native_impl(const char* path,rs_checkpoint_budgets budgets,rs_checkpoint_limits limits,
    rs_checkpoint_metrics& report,error& err,const rs_checkpoint_detail::source_objective* objective) const noexcept {
  report={};report.attempted=true;
  if(!fixed_storage()){report.status=usable()?rs_status::unsupported:rs_status::invalid;
    return fail(err,usable()?errc::unsupported:errc::invalid_graph,0,"RS checkpoint requires one ready fixed witness");}
  report.normalization=metrics().normalization;
  report.reload_normalization=report.normalization==rs_normalization::lexical_left_comb?
    rs_normalization::lexical_left_comb:rs_normalization::input_order_left_comb;
  memory_budget* all[]{budgets.writer,budgets.reload_graph,budgets.reload_fold,budgets.query};
  for(unsigned i=0;i<4;++i){
    if(!all[i]||all[i]==storage_->memory_||all[i]==storage_->observation_owner_->memory_){report.status=rs_status::invalid;
      return fail(err,errc::invalid_graph,0,"RS checkpoint needs four private budgets");}
    for(unsigned j=0;j<i;++j)if(all[i]==all[j]){report.status=rs_status::invalid;
      return fail(err,errc::invalid_graph,0,"RS checkpoint budgets must be distinct");}
  }
  auto& query=*budgets.query;const auto* owner=storage_->observation_owner_;const auto& observed=owner->observations_;
  report.logical_leaves=observed.leaf_count();report.sites=observed.site_count();report.classes=observed.class_count();
  const auto take=[&](uint64_t count,uint64_t& phase) noexcept {
    if(limits.cancellation.stop_requested()){report.cancelled=true;return fail(err,errc::resource_limit,report.work,"RS checkpoint cancelled");}
    if(count>limits.work.max_work-report.work)return fail(err,errc::resource_limit,report.work,"RS checkpoint work limit reached");
    report.work+=count;phase+=count;return true;
  };
  // Fresh fixed-tree verification on each independent observation owner. The
  // binary Fitch recurrence is the unit-cost four-state recurrence reduced to
  // one mask intersection/union; general fixed nodes keep the full recurrence.
  // Cursor state belongs only to this invocation and never supplies a score.
  const auto score_fresh=[&](const rs_fold& tree,rs_score_metrics& result) noexcept {
    result={};result.resolution=tree.metrics().normalization!=rs_normalization::lexical_left_comb?
      rs_resolution::fixed_binary:rs_resolution::canonical_left_comb;
    if(!tree.fixed_storage()||!tree.storage_->observation_owner_){result.status=rs_status::invalid;
      return fail(err,errc::invalid_graph,0,"RS checkpoint fresh score needs a ready fixed owner");}
    const auto* backing=tree.storage_.get();const auto* observation=backing->observation_owner_;
    const auto& data=observation->observations_;const auto& names=observation->canonical_to_observation_;
    result.prepared=true;result.nodes=backing->nodes_.size();result.edges=backing->alternatives_.size();
    result.logical_leaves=data.leaf_count();result.physical_leaves=data.physical_leaf_count();
    result.payloads=data.payload_count();result.sites=data.site_count();result.classes=data.class_count();
    result.observation_entries=tree.metrics().observations.observation_entries;
    const auto available=limits.work.max_work-report.work;
    const auto charge=[&](uint64_t count=1) noexcept {
      if(result.work>available||count>available-result.work)
        return fail(err,errc::resource_limit,result.work,"RS checkpoint fresh score work limit reached");
      result.work+=count;return true;
    };
    const auto current=[&]() noexcept {
      if(limits.cancellation.stop_requested()){
        report.cancelled=true;return fail(err,errc::resource_limit,result.work,"RS checkpoint fresh score cancelled");}
      return charge(0);
    };
    struct message {uint64_t baseline{};uint8_t states{};};
    struct payload_cursor {uint64_t next{},site{},class_id{__UINT64_MAX__};uint8_t mask{};};
    const bool done=[&]() noexcept {
      if(!current()||!data.usable()||names.size()!=data.leaves_.size()||backing->root_>=backing->nodes_.size())
        return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"RS checkpoint observation owner is invalid");
      buffer<message> messages{query,true};buffer<payload_cursor> cursors{query,true};
      if(!messages.resize(backing->nodes_.size(),err)||!cursors.resize(data.payloads_.size(),err))return false;
      for(size_t id=0;id<data.payloads_.size();++id){
        if(!current()||!charge())return false;const auto& row=data.payloads_[id];
        if(row.begin>data.entries_.size()||row.count>data.entries_.size()-row.begin)
          return fail(err,errc::invalid_graph,id,"RS checkpoint observation payload span is invalid");
        uint64_t previous{};
        for(uint64_t at=0;at<row.count;++at){
          if(!charge())return false;const auto& entry=data.entries_[size_t(row.begin+at)];
          if(!entry.site||entry.site<=previous||entry.site>data.reference_.size()||!entry.mask||entry.mask>15)
            return fail(err,errc::invalid_graph,entry.site,"RS checkpoint observation payload entry is invalid");
          previous=entry.site;
        }
        cursors[id]={row.begin,0,__UINT64_MAX__,0};query.note_copy(sizeof(payload_cursor));
      }
      // Validate immutable topology/name geometry once, outside every class.
      for(size_t id=0;id<backing->nodes_.size();++id){
        if(!current()||!charge())return false;const auto& form=backing->nodes_[id];
        if(form.logical_leaf!=__UINT64_MAX__){
          if(form.logical_leaf>=names.size()||names[size_t(form.logical_leaf)]>=data.leaves_.size()||
             data.leaves_[size_t(names[size_t(form.logical_leaf)])].payload>=cursors.size())
            return fail(err,errc::invalid_graph,id,"RS checkpoint logical observation binding is invalid");
          continue;
        }
        if(form.partition_count!=1||form.partitions_begin>=backing->partitions_.size())
          return fail(err,errc::unsupported,id,"RS checkpoint fresh score needs fixed partitions");
        const auto& part=backing->partitions_[size_t(form.partitions_begin)];
        if(part.slots_begin>backing->slots_.size()||part.slot_count>backing->slots_.size()-part.slots_begin)
          return fail(err,errc::invalid_graph,id,"RS checkpoint fixed slot span is invalid");
        for(uint64_t s=0;s<part.slot_count;++s){
          if(!charge())return false;const auto& slot=backing->slots_[size_t(part.slots_begin+s)];
          if(slot.alternative_count!=1||slot.alternatives_begin>=backing->alternatives_.size())
            return fail(err,errc::unsupported,id,"RS checkpoint fresh score needs fixed alternatives");
          if(backing->alternatives_[size_t(slot.alternatives_begin)]>=id)
            return fail(err,errc::invalid_graph,id,"RS checkpoint score topology is not child-before-parent");
        }
      }
      uint64_t class_sites{};
      for(size_t cls=0;cls<data.classes_.size();++cls){
        if(!current()||!charge())return false;const auto& site_class=data.classes_[cls];const auto site=site_class.representative_site;
        if(!site||site>data.reference_.size()||site_class.reference>3||
           site_class.reference!=data.reference_[size_t(site-1)]||!site_class.weight||
           !checked_add(class_sites,site_class.weight,class_sites))
          return fail(err,errc::invalid_graph,site,"RS checkpoint weighted class is invalid");
        for(size_t id=0;id<backing->nodes_.size();++id){
          const auto& form=backing->nodes_[id];auto& output=messages[id];
          if(form.logical_leaf!=__UINT64_MAX__){
            if(!charge())return false;
            const auto payload=data.leaves_[size_t(names[size_t(form.logical_leaf)])].payload;
            auto& cursor=cursors[size_t(payload)];
            if(cursor.class_id!=cls){
              if(!charge())return false;const auto& row=data.payloads_[size_t(payload)];
              // Ordinary classes have increasing representatives. Resetting
              // also keeps the decoder exact for any other class ordering.
              if(site<cursor.site)cursor.next=row.begin;
              const auto end=row.begin+row.count;
              while(cursor.next<end&&data.entries_[size_t(cursor.next)].site<site){
                if(!charge())return false;++cursor.next;
              }
              cursor.mask=cursor.next<end&&data.entries_[size_t(cursor.next)].site==site?
                data.entries_[size_t(cursor.next)].mask:uint8_t(1u<<site_class.reference);
              cursor.site=site;cursor.class_id=cls;
            }
            output={0,cursor.mask};continue;
          }
          const auto& part=backing->partitions_[size_t(form.partitions_begin)];
          if(part.slot_count==2){
            if(!charge(2))return false;
            const auto& left=messages[size_t(backing->alternatives_[size_t(backing->slots_[size_t(part.slots_begin)].alternatives_begin)])];
            const auto& right=messages[size_t(backing->alternatives_[size_t(backing->slots_[size_t(part.slots_begin+1)].alternatives_begin)])];
            const auto common=uint8_t(left.states&right.states);uint64_t baseline{};
            if(!checked_add(left.baseline,right.baseline,baseline)||!checked_add(baseline,uint64_t(!common),baseline))
              return fail(err,errc::overflow,id,"RS checkpoint binary inside cost overflows");
            output={baseline,common?common:uint8_t(left.states|right.states)};
          }else{
            uint64_t inside[4]{};
            for(unsigned state=0;state<4;++state)for(uint64_t s=0;s<part.slot_count;++s){
              if(!charge())return false;
              const auto child=backing->alternatives_[size_t(backing->slots_[size_t(part.slots_begin+s)].alternatives_begin)];
              const auto& value=messages[size_t(child)];uint64_t cost{};
              if(!checked_add(value.baseline,uint64_t(!(value.states&(1u<<state))),cost)||
                 !checked_add(inside[state],cost,inside[state]))
                return fail(err,errc::overflow,id,"RS checkpoint general inside cost overflows");
            }
            auto minimum=inside[0];for(unsigned state=1;state<4;++state)if(inside[state]<minimum)minimum=inside[state];
            uint8_t states{};for(unsigned state=0;state<4;++state)if(inside[state]==minimum)states|=uint8_t(1u<<state);
            output={minimum,states};
          }
        }
        if(!charge())return false;const auto& root=messages[size_t(backing->root_)];
        const uint64_t ua=!(root.states&(1u<<site_class.reference));uint64_t total{},weighted{},weighted_ua{};
        if(!checked_add(root.baseline,ua,total)||!checked_mul(total,site_class.weight,weighted)||
           !checked_mul(ua,site_class.weight,weighted_ua)||!checked_add(result.score,weighted,result.score)||
           !checked_add(result.ua_score,weighted_ua,result.ua_score))
          return fail(err,errc::overflow,site,"RS checkpoint weighted TOTAL/UA overflows");
      }
      if(class_sites!=data.reference_.size())return fail(err,errc::invalid_graph,class_sites,"RS checkpoint classes do not cover all sites");
      return current();
    }();
    if(!done)result.score=result.ua_score=0;
    result.completed=done;result.status=done?rs_status::complete:err.code==errc::resource_limit?rs_status::incomplete:
      err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
    return done;
  };
  native_detail::owned_native_file file{query};
  rs_fold receipt_pin{};
  const bool completed=[&]() noexcept {
    if(!take(0,report.plan_work))return false;
    if(!path||!*path||!strcmp(path,"-"))return fail(err,errc::malformed,0,"RS checkpoint needs a nonempty file path");
    if(!checked_add(node_count(),1,report.nodes)||report.nodes>uint64_t(__INT64_MAX__)||report.nodes>limits.max_nodes||
       node_count()>limits.max_edges)return fail(err,errc::resource_limit,node_count(),"RS checkpoint topology record limit reached");
    report.edges=node_count();
    if(objective){
      if(!take(1,report.comparison_work))return false;
      ++report.source_receipt_work;
      // Exact immutable backing identity binds topology, original observation
      // owner, objective policy and construction provenance. A same-score or
      // merely compatible different tree cannot supply this receipt.
      if(objective->whole_verified&&objective->source&&objective->ua<=objective->total&&
         shares_backing(*objective->source)){
        if(!receipt_pin.share_from(*objective->source,err))return false;
        query.note_copy(sizeof(rs_fold*));
        report.reused_source_total=objective->total;report.reused_source_ua=objective->ua;
        report.source_score_reused=true;
      }
    }
    bool scored=true;
    if(!report.source_score_reused){
      scored=score_fresh(*this,report.source_score);
      report.work+=report.source_score.work;report.verification_work+=report.source_score.work;
    }
    if(limits.cancellation.stop_requested())report.cancelled=true;
    if(!scored||!take(0,report.verification_work))return false;
    constexpr uint64_t none=__UINT64_MAX__;
    buffer<uint64_t> parents{query,true},clades{query,true},edge_sizes{query,true};buffer<uint8_t> seen{query,true};
    if(!parents.resize(size_t(node_count()),err)||!clades.resize(size_t(node_count()),err)||
       !edge_sizes.resize(size_t(node_count()),err)||!seen.resize(size_t(report.logical_leaves),err))return false;
    for(size_t i=0;i<parents.size();++i){if(!take(1,report.plan_work))return false;parents[i]=none;}
    for(uint64_t id=0;id<node_count();++id){
      if(!take(1,report.plan_work))return false;
      const auto& form=*node(id);
      if(form.logical_leaf!=none){
        if(form.partition_count||form.logical_leaf>=seen.size()||seen[size_t(form.logical_leaf)])
          return fail(err,errc::invalid_graph,id,"RS checkpoint terminal identity is invalid");
        seen[size_t(form.logical_leaf)]=1;continue;
      }
      if(form.partition_count!=1)return fail(err,errc::unsupported,id,"RS checkpoint does not save grammar choices");
      const auto* part=partition(form.partitions_begin);
      if(!part||part->slot_count<2)return fail(err,errc::invalid_graph,id,"RS checkpoint fixed partition is invalid");
      for(uint64_t s=0;s<part->slot_count;++s){
        if(!take(1,report.plan_work))return false;
        const auto* selected=slot(part->slots_begin+s);
        if(!selected||selected->alternative_count!=1)return fail(err,errc::unsupported,id,"RS checkpoint slot is not fixed");
        const auto child=alternative(selected->alternatives_begin);
        if(child>=id||parents[size_t(child)]!=none)return fail(err,errc::invalid_graph,id,"RS checkpoint topology is not an ordinary tree");
        parents[size_t(child)]=id;clades[size_t(child)]=s;
      }
    }
    for(uint64_t id=0;id<node_count();++id){if(!take(1,report.plan_work))return false;
      if((id==root())!=(parents[size_t(id)]==none))return fail(err,errc::invalid_graph,id,"RS checkpoint root or parent is invalid");}
    for(size_t i=0;i<seen.size();++i){if(!take(1,report.plan_work))return false;
      if(!seen[i])return fail(err,errc::invalid_graph,i,"RS checkpoint omits a logical name");}
    const auto payload=[&](uint64_t rank) noexcept -> const rs_tree::observation_payload* {
      if(rank>=owner->canonical_to_observation_.size())return nullptr;
      const auto leaf=owner->canonical_to_observation_[size_t(rank)];
      if(leaf>=observed.leaves_.size()||observed.leaves_[size_t(leaf)].payload>=observed.payloads_.size())return nullptr;
      const auto& row=observed.payloads_[size_t(observed.leaves_[size_t(leaf)].payload)];
      return row.begin<=observed.entries_.size()&&row.count<=observed.entries_.size()-row.begin?&row:nullptr;
    };
    const auto add=[&](uint64_t& count,uint64_t extra) noexcept {
      return checked_add(count,extra,count)||fail(err,errc::overflow,0,"RS checkpoint wire size overflows");
    };
    const auto text_size=[&](uint64_t& count,uint64_t bytes) noexcept {
      return add(count,1+checkpoint_varint(bytes))&&add(count,bytes);
    };
    uint64_t expected{};
    const auto plan_edge=[&](uint64_t id,uint64_t edge_id) noexcept {
      if(!take(1,report.plan_work))return false;
      const auto parent=id==root()?0:parents[size_t(id)]+1;
      auto bytes=checkpoint_scalar(edge_id)+checkpoint_scalar(parent)+checkpoint_scalar(id==root()?0:clades[size_t(id)])+checkpoint_scalar(id+1)+5;
      const auto rank=node(id)->logical_leaf;
      if(rank!=none){const auto* row=payload(rank);if(!row)return fail(err,errc::invalid_graph,rank,"RS checkpoint sparse payload is invalid");
        uint64_t previous{};
        for(uint64_t at=0;at<row->count;++at){
          if(!take(1,report.plan_work))return false;
          const auto& entry=observed.entries_[size_t(row->begin+at)];
          if(!entry.site||entry.site<=previous||entry.site>report.sites||entry.site>uint64_t(__INT32_MAX__)||!entry.mask||entry.mask>15)
            return fail(err,errc::unsupported,entry.site,"RS checkpoint sparse mask or wire position is unsupported");
          previous=entry.site;const auto reference=observed.reference_[size_t(entry.site-1)];
          const auto alleles=mask_size(entry.mask);uint64_t nested=checkpoint_scalar(entry.site)+checkpoint_scalar(reference);
          if(!take(alleles,report.plan_work)||!text_size(nested,alleles)||!text_size(bytes,nested)||
             !add(report.sparse_entries,1)||!add(report.wire.alleles,alleles))return false;
        }
      }
      if(bytes>limits.max_record_bytes)return fail(err,errc::resource_limit,bytes,"RS checkpoint edge record byte limit reached");
      edge_sizes[size_t(id)]=bytes;return text_size(expected,bytes);
    };
    if(!plan_edge(root(),0))return false;
    uint64_t edge_id=1;
    for(uint64_t id=0;id<node_count();++id)if(id!=root()&&!plan_edge(id,edge_id++))return false;
    if(!text_size(expected,checkpoint_scalar(0)))return false;
    for(uint64_t id=0;id<node_count();++id){
      if(!take(1,report.plan_work))return false;
      auto bytes=checkpoint_scalar(id+1);const auto rank=node(id)->logical_leaf;
      if(rank!=none){const auto full=name(rank);
        if(!full.size)return fail(err,errc::invalid_graph,rank,"RS checkpoint sample name is empty");
        if(!take(full.size,report.plan_work)||!text_size(bytes,full.size)||!add(report.name_bytes,full.size))return false;}
      if(bytes>limits.max_record_bytes)return fail(err,errc::resource_limit,bytes,"RS checkpoint node record byte limit reached");
      if(!text_size(expected,bytes))return false;
    }
    const auto identity=observed.reference_identity();
    if(identity.size>limits.max_record_bytes||report.sites>limits.max_record_bytes)
      return fail(err,errc::resource_limit,report.sites,"RS checkpoint reference record byte limit reached");
    if(!take(identity.size,report.plan_work)||!take(report.sites,report.plan_work)||
       (identity.size&&!text_size(expected,identity.size))||!text_size(expected,report.sites))return false;
    if(expected>limits.max_output_bytes)return fail(err,errc::resource_limit,expected,"RS checkpoint output byte limit reached");
    report.wire.nodes=report.nodes;report.wire.edges=report.edges;report.wire.mutations=report.sparse_entries;
    const auto write_begin=clock_ns();
    const auto writer_allocations=budgets.writer->allocation_count(),writer_copies=budgets.writer->tracked_copy_bytes();
    const bool written=[&]() noexcept {
      native_detail::writer writer{*budgets.writer,err,report.wire,file.output()};
      if(!writer.prepare()||!file.create(path,err)||!writer.attach())return false;
      const auto write_edge=[&](uint64_t id,uint64_t index) noexcept {
        if(!take(1,report.write_work))return false;
        if(!writer.message(1,edge_sizes[size_t(id)])||!writer.scalar(1,index)||!writer.scalar(2,id==root()?0:parents[size_t(id)]+1)||
           !writer.scalar(3,id==root()?0:clades[size_t(id)])||!writer.scalar(4,id+1))return false;
        const auto rank=node(id)->logical_leaf;
        if(rank!=none){const auto* row=payload(rank);if(!row)return fail(err,errc::invalid_graph,rank,"RS checkpoint sparse payload changed");
          for(uint64_t at=0;at<row->count;++at){
            if(!take(1,report.write_work))return false;
            const auto& entry=observed.entries_[size_t(row->begin+at)];const auto reference=observed.reference_[size_t(entry.site-1)];
            const auto count=mask_size(entry.mask);uint64_t nested=checkpoint_scalar(entry.site)+checkpoint_scalar(reference);
            if(!text_size(nested,count)||!writer.message(5,nested)||!writer.scalar(1,entry.site)||!writer.scalar(2,reference)||!writer.message(3,count))return false;
            for(unsigned a=0;a<4;++a)if(entry.mask&(1u<<a)){
              if(!take(1,report.write_work)||!writer.integer(a))return false;
            }
          }
        }
        // Unit metadata weight. RS scoring is defined by state changes.
        return writer.byte(uint8_t((6u<<3)|5u))&&writer.byte(0)&&writer.byte(0)&&writer.byte(128)&&writer.byte(63);
      };
      if(!write_edge(root(),0))return false;
      uint64_t index=1;
      for(uint64_t id=0;id<node_count();++id)if(id!=root()&&!write_edge(id,index++))return false;
      if(!take(1,report.write_work)||!writer.message(2,checkpoint_scalar(0))||!writer.scalar(1,0))return false;
      for(uint64_t id=0;id<node_count();++id){
        if(!take(1,report.write_work))return false;
        auto count=checkpoint_scalar(id+1);const auto rank=node(id)->logical_leaf;
        if(rank!=none&&!text_size(count,name(rank).size))return false;
        if(!writer.message(2,count)||!writer.scalar(1,id+1))return false;
        if(rank!=none){const auto full=name(rank);
          if(!take(full.size,report.write_work)||!writer.text(2,full))return false;}
      }
      if(identity.size&&(!take(identity.size,report.write_work)||!writer.text(3,identity)))return false;
      if(!writer.message(4,report.sites))return false;
      for(uint64_t site=0;site<report.sites;++site){if(!take(1,report.write_work)||!writer.byte(uint8_t("ACGT"[observed.reference_[size_t(site)]])))return false;}
      return writer.finish();
    }();
    report.wire.total_ns=clock_ns()-write_begin;
    report.wire.allocations=budgets.writer->allocation_count()-writer_allocations;
    report.wire.tracked_copy_bytes=budgets.writer->tracked_copy_bytes()-writer_copies;
    if(!written||!take(0,report.write_work))return false;
    if(report.wire.encoded_bytes!=expected||report.wire.bytes_written!=expected)
      return fail(err,errc::invalid_graph,expected,"RS checkpoint wire byte plan disagrees with writer");
    rs_fold restored{};
    {
      input_source input{};graph loaded{};
      const input_limits input_bounds{.max_input_bytes=limits.max_output_bytes,.max_spool_bytes=limits.max_output_bytes};
      if(!input.open(file.path(),input_bounds,*budgets.reload_graph,err))return false;
      report.mapped_bytes=input.metrics().mapped_bytes;
      const load_options graph_options{.memory=budgets.reload_graph,.storage=limits.storage,.workers=1,
        .max_record_bytes=limits.max_record_bytes,.max_nodes=limits.max_nodes,.max_edges=limits.max_edges};
      if(!take(0,report.reload_work))return false;
      // Existing loader/finalization has its own byte/record limits. Its
      // internal work and cancellation are not covered by the RS meter.
      if(!load_native(input.view(),graph_options,loaded,err))return false;
      if(!take(0,report.reload_work)||!finalize_graph(loaded,graph_options,err))return false;
      report.reload_nodes=loaded.nodes.size();report.reload_edges=loaded.edges.size();
      if(!take(0,report.reload_work))return false;
      rs_fold_metrics preparation{};
      const load_options fold_options{.memory=budgets.reload_fold,.storage=limits.storage,
        .force_hash_collisions=storage_->force_collisions_,.workers=1,.max_record_bytes=limits.max_record_bytes,
        .max_nodes=limits.max_nodes,.max_edges=limits.max_edges};
      const bool prepared=restored.initialize(loaded,fold_options,report.reload_normalization,
        {limits.work.max_work-report.work},preparation,err);
      report.work+=preparation.work;report.reload_work+=preparation.work;
      if(limits.cancellation.stop_requested())report.cancelled=true;
      if(!prepared||!take(0,report.reload_work))return false;
    }
    const bool compatible=compatible_with(restored,query,{limits.work.max_work-report.work},report.compatibility,err);
    report.work+=report.compatibility.work;report.comparison_work+=report.compatibility.work;
    if(limits.cancellation.stop_requested())report.cancelled=true;
    if(!compatible||!take(0,report.comparison_work))return false;
    if(!report.compatibility.compatible)return fail(err,errc::invalid_graph,0,"RS checkpoint changed original observations or reference");
    if(restored.node_count()!=node_count())return fail(err,errc::invalid_graph,0,"RS checkpoint changed fixed topology size");
    struct pair {uint64_t source{},reload{};};buffer<pair> pending{query,true};
    if(!pending.push({root(),restored.root()},err))return false;
    uint64_t compared{};
    while(!pending.empty()){
      if(!take(1,report.topology_work))return false;
      const auto current=pending[pending.size()-1];pending.pop();++compared;
      const auto* a=node(current.source);const auto* b=restored.node(current.reload);
      if(!a||!b||a->logical_leaf!=b->logical_leaf||a->partition_count!=b->partition_count)
        return fail(err,errc::invalid_graph,compared,"RS checkpoint changed a fixed topology node");
      if(a->logical_leaf!=none)continue;
      const auto* ap=partition(a->partitions_begin);const auto* bp=restored.partition(b->partitions_begin);
      if(!ap||!bp||ap->slot_count!=bp->slot_count)return fail(err,errc::invalid_graph,compared,"RS checkpoint changed a fixed partition");
      for(uint64_t s=0;s<ap->slot_count;++s){
        if(!take(1,report.topology_work))return false;
        const auto* as=slot(ap->slots_begin+s);const auto* bs=restored.slot(bp->slots_begin+s);
        if(!as||!bs||as->alternative_count!=1||bs->alternative_count!=1)
          return fail(err,errc::invalid_graph,compared,"RS checkpoint changed a fixed slot");
        if(!pending.push({alternative(as->alternatives_begin),restored.alternative(bs->alternatives_begin)},err))return false;
      }
    }
    if(compared!=node_count())return fail(err,errc::invalid_graph,compared,"RS checkpoint topology comparison is incomplete");
    const bool rescored=score_fresh(restored,report.reload_score);
    report.work+=report.reload_score.work;report.verification_work+=report.reload_score.work;
    if(limits.cancellation.stop_requested())report.cancelled=true;
    if(!rescored||!take(0,report.verification_work))return false;
    const auto expected_total=report.source_score_reused?report.reused_source_total:report.source_score.score;
    const auto expected_ua=report.source_score_reused?report.reused_source_ua:report.source_score.ua_score;
    if(expected_total!=report.reload_score.score||expected_ua!=report.reload_score.ua_score)
      return fail(err,errc::invalid_graph,0,"RS checkpoint fixed TOTAL/UA verification disagrees");
    if(!file.publish_no_replace(err))return false;
    report.published=true;return true;
  }();
  file.cancel();
  report.completed=completed;report.verified=completed;
  report.status=completed?rs_status::complete:err.code==errc::resource_limit?rs_status::incomplete:
    err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
  if(!completed){
    report.reused_source_total=report.reused_source_ua=0;
    report.source_score.score=0;report.source_score.ua_score=0;report.source_score.completed=false;
    report.reload_score.score=0;report.reload_score.ua_score=0;report.reload_score.completed=false;
    if(report.source_score.prepared)report.source_score.status=report.status;
    if(report.reload_score.prepared)report.reload_score.status=report.status;
  }
  return completed;
}
} // namespace ogi_phylo
