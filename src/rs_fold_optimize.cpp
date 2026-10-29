#include "rs_fold_internal.hpp"
#include "rs_envelope_internal.hpp"
#include "rs_joint_profiles.hpp"

namespace ogi_phylo {
bool rs_fold::optimize_root_from(const rs_fold& source,const load_options& output,memory_budget& query,
    rs_joint_limits limits,rs_joint_metrics& report,error& err) noexcept {
  report={};
  if(attempted_){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS joint output initialized twice");}
  attempted_=true;
  if(!source.usable()){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS joint search needs a ready source grammar");}
  if(!output.memory||output.memory==&query||output.memory==source.storage_->memory_||
     output.memory==source.storage_->observation_owner_->memory_||&query==source.storage_->memory_||
     &query==source.storage_->observation_owner_->memory_){report.status=rs_status::invalid;
    return fail(err,errc::invalid_graph,0,"RS joint search needs private output and query budgets");}
  const auto& observed=source.observations();report.classes=observed.class_count();report.sites=observed.site_count();report.logical_leaves=observed.leaf_count();
  rs_envelope_limits kernel_limits{.work=limits.work,.max_classes=limits.max_classes,.tile_classes=limits.tile_classes,
    .cancellation=limits.cancellation,.retain_rows=false};
  rs_envelope_detail::meter work{kernel_limits,report.work,report.cancelled,err};
  buffer<uint64_t> winner{query,true};uint64_t winning_partition=__UINT64_MAX__,winning_derivation=__UINT64_MAX__,best_score{},best_ua{};
  const bool completed=[&]() noexcept {
    if(!work.take())return false;
    if(output.root_boundary.storage||output.root_boundary.genome.id||output.root_boundary.genome.count)
      return fail(err,errc::unsupported,0,"RS joint search keeps the original fixed-reference UA");
    if(!limits.tile_classes)return fail(err,errc::invalid_graph,0,"RS joint tile width must be positive");
    if(!limits.batch_derivations)return fail(err,errc::invalid_graph,0,"RS joint batch width must be positive");
    if(report.classes>limits.max_classes)return fail(err,errc::resource_limit,report.classes,"RS joint class limit reached");
    // Search scratch retires before the one materialization and verification.
    const bool searched=[&]() noexcept {
      rs_envelope_detail::query grammar{query};const auto root=source.root_form();
      const bool prepared=source.prepare_envelope_query(&root,1,grammar,work);
      report.reachable_forms=grammar.metrics.reachable_forms;report.partitions=grammar.metrics.partitions;
      report.slots=grammar.metrics.slots;report.alternatives=grammar.metrics.alternatives;
      report.memo_hits=grammar.metrics.memo_hits;report.memo_probes=grammar.metrics.memo_probes;
      if(!prepared)return false;
      if(grammar.nodes.empty())return fail(err,errc::invalid_graph,0,"RS joint grammar has no root");
      const auto root_node=grammar.nodes[0];report.root_partitions=root_node.partition_count;
      // Below-root envelopes are exact only when every selected form is fixed.
      // Also reject output aliases of every source owner actually read here.
      for(size_t id=0;id<grammar.nodes.size();++id){
        if(!work.take())return false;
        const auto& node=grammar.nodes[id];const auto* owner=static_cast<const backing*>(node.ref.owner_);
        if(output.memory==owner->memory_)return fail(err,errc::invalid_graph,id,"RS joint output aliases a retained form owner");
        if(id&&node.logical_leaf==__UINT64_MAX__&&node.partition_count!=1)
          return fail(err,errc::unsupported,id,"RS joint search supports choices only at the grammar root");
        for(uint64_t p=0;p<node.partition_count;++p){
          if(!work.take())return false;
          rs_partition_ref pr{};rs_partition_view pv{};
          if(!source.partition_at(node.ref,p,pr,err)||!source.partition_view(pr,pv,err))return false;
          if(output.memory==static_cast<const backing*>(pr.owner_)->memory_)
            return fail(err,errc::invalid_graph,id,"RS joint output aliases a retained partition owner");
          for(uint64_t s=0;s<pv.slot_count;++s){
            if(!work.take())return false;
            rs_slot_ref sr{};rs_slot_view sv{};
            if(!source.slot_at(pr,s,sr,err)||!source.slot_view(sr,sv,err))return false;
            if(output.memory==static_cast<const backing*>(sr.owner_)->memory_)
              return fail(err,errc::invalid_graph,id,"RS joint output aliases a retained slot owner");
            if(id&&sv.alternative_count!=1)
              return fail(err,errc::unsupported,id,"RS joint search does not optimize descendant choices");
          }
        }
      }
      struct product {uint64_t partition{},first{},count{},slots_begin{},slot_count{},profile_begin{},retained_count{};};
      buffer<product> products{query,true};uint64_t max_slots{},root_slots{};bool has_choices{};
      if(root_node.logical_leaf!=__UINT64_MAX__){
        if(!limits.max_derivations)return fail(err,errc::resource_limit,0,"RS joint derivation limit reached");
        if(!products.push({__UINT64_MAX__,0,1,0,0,0,1},err))return false;
        report.derivations=1;
      }else for(uint64_t p=0;p<root_node.partition_count;++p){
        if(!work.take())return false;
        const auto& part=grammar.partitions[size_t(root_node.partitions_begin+p)];uint64_t count=1;
        for(uint64_t s=0;s<part.slot_count;++s){
          if(!work.take())return false;
          const auto alternatives=grammar.slots[size_t(part.slots_begin+s)].child_count;
          if(!alternatives)return fail(err,errc::invalid_graph,s,"RS joint root slot is empty");
          if(alternatives>1)has_choices=true;
          if(count>limits.max_derivations/alternatives)return fail(err,errc::resource_limit,limits.max_derivations,"RS joint derivation limit reached");
          count*=alternatives;
        }
        if(count>limits.max_derivations-report.derivations)
          return fail(err,errc::resource_limit,limits.max_derivations,"RS joint derivation limit reached");
        if(!products.push({p,report.derivations,count,part.slots_begin,part.slot_count,root_slots,count},err))return false;
        if(!checked_add(root_slots,part.slot_count,root_slots))return fail(err,errc::overflow,p,"RS root slot span overflows");
        report.derivations+=count;if(part.slot_count>max_slots)max_slots=part.slot_count;
      }
      if(!report.derivations)return fail(err,errc::invalid_graph,0,"RS joint root has no derivation");
      report.prepared=true;
      const auto width=report.classes<limits.tile_classes?report.classes:limits.tile_classes;uint64_t cells{};
      if(!width||!checked_mul(grammar.nodes.size(),width,cells)||cells>__SIZE_MAX__||width>__SIZE_MAX__||
         max_slots>__SIZE_MAX__)
        return fail(err,errc::overflow,0,"RS joint scratch span overflows");
      buffer<uint64_t> choices{query,true};
      buffer<rs_envelope_detail::message> plane{query,true};buffer<rs_envelope_detail::cost_row> inside{query,true};
      if(!choices.resize(size_t(max_slots),err)||
         !plane.resize(size_t(cells),err)||!inside.resize(size_t(width),err))return false;
      report.max_tile_classes=width;
      rs_joint_detail::profiles profiles{query};const bool reduce=limits.reduce_profiles&&has_choices;
      const auto tile=[&](uint64_t first,uint64_t count) noexcept {
        if(!work.take())return false;
        ++report.tiles;
        return source.envelope_tile(observed,grammar,first,count,width,plane,inside,work,report.node_class_cells);
      };
      if(reduce){
        const auto begin=report.work;
        const bool reduced=[&]() noexcept {
          if(!profiles.initialize(grammar,root_node,work,report))return false;
          for(uint64_t first=0;first<report.classes;){
            const auto remaining=report.classes-first,count=remaining<width?remaining:width;
            if(!tile(first,count)||!profiles.hash_tile(observed,first,count,width,plane,work,report))return false;
            first+=count;
          }
          bool remaining{};
          do{
            bool compare{};
            if(!profiles.begin_equality(source.storage_->force_collisions_,compare,work))return false;
            if(compare){
              if(!work.take())return false;
              ++report.profile_equality_passes;
              for(uint64_t first=0;first<report.classes;){
                const auto left=report.classes-first,count=left<width?left:width;
                if(!tile(first,count)||!profiles.compare_tile(count,width,plane,work,report))return false;
                first+=count;
              }
            }
            if(!profiles.end_equality(remaining,work,report))return false;
          }while(remaining);
          return profiles.finish(work,report);
        }();
        report.profile_work=report.work-begin;
        if(!reduced)return false;
        for(auto& product:products){
          if(!work.take())return false;
          product.retained_count=1;
          for(uint64_t s=0;s<product.slot_count;++s){
            if(!work.take())return false;
            const auto radix=profiles.slots[size_t(product.profile_begin+s)].retained_count;
            if(!radix||!checked_mul(product.retained_count,radix,product.retained_count)||product.retained_count>product.count)
              return fail(err,errc::invalid_graph,s,"RS retained product span is invalid");
          }
        }
      }
      for(const auto& product:products){
        if(!work.take())return false;
        if(!checked_add(report.retained_derivations,product.retained_count,report.retained_derivations))
          return fail(err,errc::overflow,0,"RS retained derivation span overflows");
      }
      // Decode a retained tuple directly into ORIGINAL slot ordinals and its
      // raw mixed-radix ID. Survivors are stored in ascending original order.
      const auto decode=[&](const product& product,uint64_t index,uint64_t& raw) noexcept {
        uint64_t multiplier=1,offset{};
        for(uint64_t s=product.slot_count;s-- >0;){
          if(!work.take())return false;
          const auto raw_radix=grammar.slots[size_t(product.slots_begin+s)].child_count;
          const auto* slot=reduce?&profiles.slots[size_t(product.profile_begin+s)]:nullptr;
          const auto radix=slot?slot->retained_count:raw_radix;
          const auto selected=index%radix;index/=radix;
          const auto original=slot?profiles.survivors[size_t(slot->retained_begin+selected)]:selected;
          uint64_t position{};
          if(original>=raw_radix||!checked_mul(original,multiplier,position)||!checked_add(offset,position,offset)||
             !checked_mul(multiplier,raw_radix,multiplier))
            return fail(err,errc::overflow,s,"RS retained tuple raw ordinal overflows");
          choices[size_t(s)]=original;
        }
        if(index||offset>=product.count||!checked_add(product.first,offset,raw))
          return fail(err,errc::invalid_graph,index,"RS retained tuple is outside the raw product");
        return true;
      };
      struct candidate {uint64_t product{},index{},raw{},total{},ua{};};
      buffer<candidate> batch{query,true};
      report.batch_capacity=limits.batch_derivations<64?limits.batch_derivations:64;
      if(report.retained_derivations<report.batch_capacity)report.batch_capacity=report.retained_derivations;
      if(!report.batch_capacity||!batch.reserve(size_t(report.batch_capacity),err))return false;
      size_t next_product{};uint64_t next_index{};bool have_best{};
      while(next_product<products.size()){
        batch.clear();
        while(batch.size()<report.batch_capacity&&next_product<products.size()){
          if(!work.take())return false;
          const auto& product=products[next_product];uint64_t raw{};
          if(!decode(product,next_index,raw)||!batch.push({uint64_t(next_product),next_index,raw,0,0},err))return false;
          query.note_copy(sizeof(candidate));
          if(++next_index==product.retained_count){++next_product;next_index=0;}
        }
        if(!work.take())return false;
        ++report.batches;
        for(uint64_t first=0;first<report.classes;){
          const auto remaining=report.classes-first,count=remaining<width?remaining:width;
          if(!tile(first,count))return false;
          for(auto& aggregate:batch){
            if(!work.take())return false;
            const auto& product=products[size_t(aggregate.product)];uint64_t raw{};
            if(!decode(product,aggregate.index,raw))return false;
            for(uint64_t column=0;column<count;++column){
              if(!work.take())return false;
              if(!checked_add(report.class_derivation_cells,1,report.class_derivation_cells))
                return fail(err,errc::overflow,0,"RS joint class/derivation counter overflows");
              const auto* cls=observed.class_info(first+column);
              if(!cls||cls->reference>3)return fail(err,errc::invalid_graph,first+column,"RS joint class mapping is invalid");
              uint64_t minimum=rs_envelope_infinity;bool reference_minimum{};
              if(!product.slot_count){const auto& leaf=plane[size_t(column)];minimum=leaf.minimum;reference_minimum=leaf.states&(1u<<cls->reference);}
              else{
                uint64_t root_inside[4]{};
                for(unsigned a=0;a<4;++a){
                  for(uint64_t s=0;s<product.slot_count;++s){
                    if(!work.take())return false;
                    const auto& selected=grammar.slots[size_t(product.slots_begin+s)];
                    const auto child=grammar.children[size_t(selected.children_begin+choices[size_t(s)])];
                    const auto& value=plane[size_t(child*width+column)];uint64_t response{};
                    if(!value.states||value.minimum==rs_envelope_infinity||
                       !checked_add(value.minimum,uint64_t(!(value.states&(1u<<a))),response)||response==rs_envelope_infinity||
                       !checked_add(root_inside[a],response,root_inside[a])||root_inside[a]==rs_envelope_infinity)
                      return fail(err,errc::overflow,first+column,"RS joint finite root cost overflows");
                  }
                  if(root_inside[a]<minimum)minimum=root_inside[a];
                }
                reference_minimum=root_inside[cls->reference]==minimum;
              }
              const auto ua=uint64_t(!reference_minimum);uint64_t score{},weighted{},weighted_ua{};
              if(minimum==rs_envelope_infinity||!checked_add(minimum,ua,score)||score==rs_envelope_infinity||
                 !checked_mul(score,cls->weight,weighted)||!checked_mul(ua,cls->weight,weighted_ua)||
                 !checked_add(aggregate.total,weighted,aggregate.total)||!checked_add(aggregate.ua,weighted_ua,aggregate.ua))
                return fail(err,errc::overflow,first+column,"RS joint weighted score overflows");
            }
          }
          first+=count;
          if(first>report.classes_completed)report.classes_completed=first;
        }
        for(const auto& aggregate:batch){
          if(!work.take())return false;
          ++report.derivations_scored;
          if(!have_best||aggregate.total<best_score){have_best=true;winning_derivation=aggregate.raw;best_score=aggregate.total;best_ua=aggregate.ua;}
        }
      }
      if(!have_best)return fail(err,errc::invalid_graph,0,"RS joint search found no complete derivation");
      for(const auto& product:products){
        if(!work.take())return false;
        if(winning_derivation<product.first||winning_derivation-product.first>=product.count)continue;
        winning_partition=product.partition;if(!winner.resize(size_t(product.slot_count),err))return false;
        auto remaining=winning_derivation-product.first;
        for(uint64_t s=product.slot_count;s-- >0;){
          if(!work.take())return false;
          const auto radix=grammar.slots[size_t(product.slots_begin+s)].child_count;
          winner[size_t(s)]=remaining%radix;remaining/=radix;
        }
        if(remaining)return fail(err,errc::invalid_graph,winning_derivation,"RS joint mixed-radix winner is invalid");
        return work.take(0);
      }
      return fail(err,errc::invalid_graph,winning_derivation,"RS joint winner has no root partition");
    }();
    if(!searched||!work.take(0))return false;
    if(!materialize_root_choice(source,winning_partition,winner,output,query,work,report,err))return false;
    if(!work.take(0))return false;
    const rs_limits verification_limits{limits.work.max_work-report.work};
    const bool verified=score(verification_limits,report.verification,err,&query);
    report.work+=report.verification.work;
    if(limits.cancellation.stop_requested())report.cancelled=true;
    if(!verified||!work.take(0))return false;
    if(report.verification.score!=best_score||report.verification.ua_score!=best_ua)
      return fail(err,errc::invalid_graph,winning_derivation,"RS joint materialized TOTAL/UA verification disagrees");
    report.score=best_score;report.ua_score=best_ua;report.selected_partition=winning_partition;
    report.selected_derivation=winning_derivation;report.selected_slots=winner.size();return true;
  }();
  report.completed=completed;report.optimal=completed;report.verified=completed;
  report.status=completed?rs_status::complete:err.code==errc::resource_limit?rs_status::incomplete:
    err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
  if(!completed){
    report.prepared=false;
    if(storage_){storage_->ready_=false;storage_->metrics_.prepared=false;storage_->metrics_.status=report.status;}
    report.score=0;report.ua_score=0;report.verification.score=0;report.verification.ua_score=0;
    report.verification.completed=false;
    if(report.verification.prepared)report.verification.status=report.status;
  }
  return completed;
}
} // namespace ogi_phylo
