#include "rs_fold_internal.hpp"
#include "rs_envelope_internal.hpp"
#include "rs_joint_profiles.hpp"
#include "rs_root_responses.hpp"
#include "rs_root_completion.hpp"
#include "rs_attached_minimum.hpp"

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
    // Search scratch retires before final witness materialization/verification.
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
      rs_joint_detail::root_responses responses{query};
      const bool reuse=limits.response_cache_cells&&report.derivations>1;
      if(reuse&&!responses.prepare(grammar,root_node,report.classes,width,limits.response_cache_cells,work,report))return false;
      // On a cache hit ONLY declared root-child message rows are valid. The
      // profile, prefix and nonleaf batch consumers below read only those rows;
      // no root/other-node/selected_inside row is consumed. Root-leaf D1 bypasses.
      const auto root_tile=[&](uint64_t first,uint64_t count) noexcept {
        if(!work.take())return false;
        if(reuse){
          ++report.response_requests;bool hit{};
          if(!responses.restore(first,count,width,plane,hit,work,report))return false;
          if(hit)return true;
        }
        ++report.tiles;
        if(!source.envelope_tile(observed,grammar,first,count,width,plane,inside,work,report.node_class_cells))return false;
        return !reuse||responses.remember(first,count,width,plane,work,report);
      };
      const auto count_retained_products=[&](uint64_t& total) noexcept {
        total=0;
        for(auto& product:products){
          if(!work.take())return false;
          product.retained_count=1;
          for(uint64_t s=0;s<product.slot_count;++s){
            if(!work.take())return false;
            const auto radix=profiles.slots[size_t(product.profile_begin+s)].retained_count;
            if(!radix||!checked_mul(product.retained_count,radix,product.retained_count)||product.retained_count>product.count)
              return fail(err,errc::invalid_graph,s,"RS retained product span is invalid");
          }
          if(!checked_add(total,product.retained_count,total))return fail(err,errc::overflow,0,"RS retained derivation span overflows");
        }
        return work.take(0);
      };
      if(reduce){
        const auto begin=report.work;
        const bool reduced=[&]() noexcept {
          if(!profiles.initialize(grammar,root_node,work,report))return false;
          for(uint64_t first=0;first<report.classes;){
            const auto remaining=report.classes-first,count=remaining<width?remaining:width;
            if(!root_tile(first,count)||!profiles.hash_tile(observed,first,count,width,plane,work,report))return false;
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
                if(!root_tile(first,count)||!profiles.compare_tile(count,width,plane,work,report))return false;
                first+=count;
              }
            }
            if(!profiles.end_equality(remaining,work,report))return false;
          }while(remaining);
          return count_retained_products(report.profile_retained_derivations);
        }();
        report.profile_work=report.work-begin;
        if(!reduced)return false;
        if(limits.reduce_dominated&&profiles.dominance_possible()){
          const auto dominance_begin=report.work;
          const bool dominated=[&]() noexcept {
            for(;;){
              bool compare{};
              if(!profiles.begin_dominance(report.classes,compare,work,report))return false;
              if(!compare)break;
              for(uint64_t first=0;first<report.classes;){
                const auto left=report.classes-first,count=left<width?left:width;
                if(!root_tile(first,count))return false;
                ++report.dominance_tiles;
                if(!profiles.dominance_tile(first,count,width,plane,work,report))return false;
                first+=count;
              }
              if(!profiles.end_dominance(work,report))return false;
            }
            uint64_t retained{};
            if(report.dominance_removed&&!count_retained_products(retained))return false;
            return work.take(0);
          }();
          report.dominance_work=report.work-dominance_begin;
          if(!dominated)return false;
        }
        const auto finish_begin=report.work;
        const bool finished=profiles.finish(work,report);
        report.profile_work+=report.work-finish_begin;
        if(!finished)return false;
      }
      for(const auto& product:products){
        if(!work.take())return false;
        if(!checked_add(report.retained_derivations,product.retained_count,report.retained_derivations))
          return fail(err,errc::overflow,0,"RS retained derivation span overflows");
      }
      if(!reduce)report.profile_retained_derivations=report.retained_derivations;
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
      bool have_best{};
      if(limits.branch_and_bound&&report.retained_derivations>1){
        report.branched=true;
        rs_joint_detail::root_completion completion{query};
        const bool complete_bounds=limits.bound_completion;
        if(complete_bounds&&!completion.prepare(report.classes,width,work,report))return false;
        const auto radix=[&](const product& product,uint64_t s) noexcept {
          return reduce?profiles.slots[size_t(product.profile_begin+s)].retained_count:
            grammar.slots[size_t(product.slots_begin+s)].child_count;
        };
        const auto original=[&](const product& product,uint64_t s,uint64_t choice) noexcept {
          if(!reduce)return choice;
          const auto& slot=profiles.slots[size_t(product.profile_begin+s)];
          return profiles.survivors[size_t(slot.retained_begin+choice)];
        };
        enum class evaluation_kind {failure,full,bound_proof,nonimproving};
        struct evaluation_result {
          evaluation_kind kind{evaluation_kind::failure};
          uint64_t total{},ua{},processed{},skipped_classes{},skipped_tiles{};
        };
        // Selected children stay fixed across ALL classes. Remaining slots
        // relax their choice separately for each class/root state. Attached M
        // already includes the child edge; the fixed-reference UA is added once.
        const auto evaluate=[&](const product& product,uint64_t depth,bool bound,bool seed_pass=false,uint64_t raw=__UINT64_MAX__) noexcept -> evaluation_result {
          evaluation_result result{evaluation_kind::full};auto& total=result.total;auto& ua_total=result.ua;
          const auto begin=report.work,completion_begin=report.completion_prepare_work;
          const bool candidate=!bound&&!seed_pass&&limits.candidate_completion&&complete_bounds;
          const bool evaluated=[&]() noexcept {
            if(!work.take())return false;
            if(candidate&&(!report.completion_ready||raw==__UINT64_MAX__||raw<=winning_derivation))
              return fail(err,errc::invalid_graph,raw,"RS candidate completion needs a later raw ordinal and verified summary");
            if(bound)++report.bound_passes;
            for(uint64_t first=0;first<report.classes;){
              const auto left=report.classes-first,count=left<width?left:width;
              if(!root_tile(first,count))return false;
              if(bound&&complete_bounds)++report.bound_completion_tiles;
              if(candidate)++report.candidate_completion_tiles;
              if(seed_pass&&complete_bounds&&!completion.collect_seed_tile(grammar,observed,first,count,width,plane,work,report))return false;
              for(uint64_t column=0;column<count;++column){
                if(!work.take())return false;
                if(bound)++report.bound_class_cells;else ++report.class_derivation_cells;
                const auto* cls=observed.class_info(first+column);
                if(!cls||cls->reference>3||!cls->weight)
                  return fail(err,errc::invalid_graph,first+column,"RS prefix class mapping is invalid");
                uint64_t costs[4]{};
                for(uint64_t s=0;s<product.slot_count;++s){
                  const auto& slot=grammar.slots[size_t(product.slots_begin+s)];
                  rs_joint_detail::attached_minimum fold{};
                  const auto alternatives=s<depth?uint64_t{1}:radix(product,s);
                  for(uint64_t k=0;k<alternatives;++k){
                    if(!work.take())return false;
                    const auto selected=s<depth?choices[size_t(s)]:original(product,s,k);
                    if(selected>=slot.child_count)return fail(err,errc::invalid_graph,s,"RS prefix alternative is invalid");
                    const auto child=grammar.children[size_t(slot.children_begin+selected)];
                    if(!child||child>=grammar.nodes.size())return fail(err,errc::invalid_graph,child,"RS prefix root child is invalid");
                    const auto& value=plane[size_t(child*width+column)];
                    ++report.root_message_reads;
                    if(!fold.add(value,err,first+column))return false;
                  }
                  rs_envelope_detail::message minimum{};
                  if(!work.take(0)||!fold.finish(minimum,err,first+column))return false;
                  // A slot response is a value relaxation, not a witness or
                  // observed mask. The raw inside row still has four costs.
                  for(unsigned a=0;a<4;++a){
                    if(!work.take())return false;
                    ++report.root_state_joins;uint64_t response{};
                    if(!checked_add(minimum.minimum,uint64_t(!(minimum.states&(1u<<a))),response)||response==rs_envelope_infinity||
                       !checked_add(costs[a],response,costs[a])||costs[a]==rs_envelope_infinity)
                      return fail(err,errc::overflow,first+column,"RS prefix finite cost overflows");
                  }
                }
                auto minimum=costs[0];for(unsigned a=1;a<4;++a)if(costs[a]<minimum)minimum=costs[a];
                const auto ua=uint64_t(costs[cls->reference]!=minimum);uint64_t score{},weighted{},weighted_ua{};
                // For integer costs, min_a(cost[a]+[a!=reference]) equals
                // min(cost)+[reference is not a minimizer], including bounds.
                if(!checked_add(minimum,ua,score)||score==rs_envelope_infinity||
                   !checked_mul(score,cls->weight,weighted)||!checked_add(total,weighted,total)||
                   !checked_mul(ua,cls->weight,weighted_ua)||!checked_add(ua_total,weighted_ua,ua_total))
                  return fail(err,errc::overflow,first+column,"RS prefix weighted cost overflows");
              }
              first+=count;
              if(!bound&&first>report.classes_completed)report.classes_completed=first;
              if(((bound&&complete_bounds)||candidate)&&first<report.classes){
                rs_joint_detail::completion_assessment assessment{};
                if(!completion.assess(first,total,best_score,assessment,work))return false;
                if(candidate)++report.candidate_checks;
                if(assessment.nonimproving){
                  if(bound){
                    uint64_t classes{},tiles{};
                    if(!checked_add(report.bound_skipped_classes,assessment.skipped_classes,classes)||
                       !checked_add(report.bound_skipped_tiles,assessment.skipped_tiles,tiles))
                      return fail(err,errc::overflow,first,"RS bound completion counters overflow");
                    report.bound_skipped_classes=classes;report.bound_skipped_tiles=tiles;
                    ++report.bound_early_completions;result.kind=evaluation_kind::bound_proof;total=assessment.lower;ua_total=0;
                  }else{
                    result.kind=evaluation_kind::nonimproving;result.processed=first;
                    result.skipped_classes=assessment.skipped_classes;result.skipped_tiles=assessment.skipped_tiles;
                    total=ua_total=0;
                  }
                  return work.take(0);
                }
              }
            }
            return work.take(0);
          }();
          if(bound)report.bound_work+=report.work-begin;
          else report.leaf_work+=(report.work-begin)-(report.completion_prepare_work-completion_begin);
          if(!evaluated)return {};
          return result;
        };
        // Only seed/strict improvements are materialized. This independently
        // checked feasible UB is never lowered from the relaxation itself.
        const auto verify_incumbent=[&](const product& product,uint64_t raw,uint64_t total,uint64_t ua) noexcept {
          const auto begin=report.work,baseline=output.memory->current();rs_joint_metrics staged{};
          const bool verified=[&]() noexcept {
            if(!work.take())return false;
            ++report.incumbent_attempts;
            if(!winner.resize(size_t(product.slot_count),err))return false;
            for(uint64_t s=0;s<product.slot_count;++s){
              if(!work.take())return false;
              winner[size_t(s)]=choices[size_t(s)];query.note_copy(sizeof(uint64_t));
            }
            rs_fold temporary{};
            if(!temporary.materialize_root_choice(source,product.partition,winner,output,query,work,staged,err)||!work.take(0))return false;
            rs_score_metrics verification{};
            const bool scored=temporary.score({limits.work.max_work-report.work},verification,err,&query);
            report.work+=verification.work;report.incumbent_score_work+=verification.work;
            if(!scored||!work.take(0))return false;
            if(verification.score!=total||verification.ua_score!=ua)
              return fail(err,errc::invalid_graph,raw,"RS prefix incumbent TOTAL/UA verification disagrees");
            return true;
          }();
          report.incumbent_work+=report.work-begin;
          if(!checked_add(report.incumbent_materialized_nodes,staged.materialized_nodes,report.incumbent_materialized_nodes)||
             !checked_add(report.incumbent_topology_copy_bytes,staged.topology_copy_bytes,report.incumbent_topology_copy_bytes))
            return fail(err,errc::overflow,raw,"RS incumbent accounting overflows");
          // The temporary owner has died on both success and failure. Existing
          // unrelated allocations in the private output budget remain intact.
          if(output.memory->current()!=baseline)
            return fail(err,errc::invalid_graph,raw,"RS temporary incumbent did not retire its owned storage");
          if(!verified||!work.take(0))return false;
          ++report.incumbents_verified;return true;
        };
        uint64_t seed{};
        const auto& first_product=products[0];
        if(!decode(first_product,0,seed))return false;
        const auto initial=evaluate(first_product,first_product.slot_count,false,true);
        if(initial.kind==evaluation_kind::failure)return false;
        if(initial.kind!=evaluation_kind::full)return fail(err,errc::invalid_graph,seed,"RS seed did not complete its score");
        ++report.derivations_scored;report.seed_derivations=1;report.seed_derivation=seed;
        if(!verify_incumbent(first_product,seed,initial.total,initial.ua))return false;
        if(complete_bounds&&!completion.finish(initial.total,work,report))return false;
        have_best=true;winning_derivation=seed;best_score=initial.total;best_ua=initial.ua;
        struct frame {uint64_t depth{},next{},first{},span{};bool entered{},contains_seed{};};
        buffer<frame> stack{query,true};
        if(max_slots==__SIZE_MAX__)return fail(err,errc::overflow,0,"RS prefix stack span overflows");
        if(!stack.reserve(size_t(max_slots+1),err))return false;
        for(size_t p=0;p<products.size();++p){
          if(!work.take())return false;
          const auto& product=products[p];
          if(!stack.push({0,0,0,product.retained_count,false,p==0},err))return false;
          query.note_copy(sizeof(frame));
          while(!stack.empty()){
            auto& current=stack[stack.size()-1];
            if(!current.entered){
              if(!work.take())return false;
              if(current.depth==product.slot_count){
                // The independently checked first survivor was covered once.
                if(!current.contains_seed){
                  uint64_t raw{};
                  if(!decode(product,current.first,raw))return false;
                  const auto evaluated=evaluate(product,current.depth,false,false,raw);
                  if(evaluated.kind==evaluation_kind::failure)return false;
                  if(evaluated.kind==evaluation_kind::nonimproving){
                    uint64_t rejected{},processed{},classes{},tiles{},pruned{};
                    if(!checked_add(report.candidate_rejected,1,rejected)||
                       !checked_add(report.candidate_rejected_class_cells,evaluated.processed,processed)||
                       !checked_add(report.candidate_skipped_classes,evaluated.skipped_classes,classes)||
                       !checked_add(report.candidate_skipped_tiles,evaluated.skipped_tiles,tiles)||
                       !checked_add(report.derivations_pruned,1,pruned))
                      return fail(err,errc::overflow,raw,"RS rejected candidate counters overflow");
                    report.candidate_rejected=rejected;report.candidate_rejected_class_cells=processed;
                    report.candidate_skipped_classes=classes;report.candidate_skipped_tiles=tiles;report.derivations_pruned=pruned;
                  }else if(evaluated.kind==evaluation_kind::full){
                    ++report.derivations_scored;
                    if(evaluated.total<best_score){
                      if(!verify_incumbent(product,raw,evaluated.total,evaluated.ua))return false;
                      winning_derivation=raw;best_score=evaluated.total;best_ua=evaluated.ua;
                    }
                  }else{
                    return fail(err,errc::invalid_graph,raw,"RS candidate returned a bound outcome");
                  }
                }
                stack.pop();continue;
              }
              ++report.prefixes_visited;if(current.depth>report.max_prefix_depth)report.max_prefix_depth=current.depth;
              const auto evaluated=evaluate(product,current.depth,true);
              if(evaluated.kind==evaluation_kind::failure)return false;
              if(evaluated.kind!=evaluation_kind::full&&evaluated.kind!=evaluation_kind::bound_proof)
                return fail(err,errc::invalid_graph,current.first,"RS proper prefix returned a candidate outcome");
              if(evaluated.total>=best_score){
                const auto uncovered=current.span-uint64_t(current.contains_seed);
                if(uncovered){
                  ++report.prefixes_pruned;
                  if(current.span>1)++report.partial_prefixes_pruned;
                  if(!checked_add(report.derivations_pruned,uncovered,report.derivations_pruned))
                    return fail(err,errc::overflow,p,"RS prefix covered span overflows");
                }
                stack.pop();continue;
              }
              current.entered=true;
            }
            const auto count=radix(product,current.depth);
            if(!count)return fail(err,errc::invalid_graph,p,"RS prefix slot is empty");
            if(current.next==count){stack.pop();continue;}
            if(!work.take())return false;
            const auto selected=current.next++,span=current.span/count;uint64_t offset{},first{};
            if(!span||current.span%count||!checked_mul(selected,span,offset)||!checked_add(current.first,offset,first))
              return fail(err,errc::invalid_graph,p,"RS prefix child span is invalid");
            choices[size_t(current.depth)]=original(product,current.depth,selected);
            const frame child{current.depth+1,0,first,span,false,current.contains_seed&&selected==0};
            if(!stack.push(child,err))return false;
            query.note_copy(sizeof(frame));
          }
        }
        uint64_t covered{};
        if(!checked_add(report.derivations_scored,report.derivations_pruned,covered)||covered!=report.retained_derivations)
          return fail(err,errc::invalid_graph,covered,"RS prefix search did not cover the retained product");
      }else{
      struct candidate {uint64_t product{},index{},raw{},total{},ua{};};
      buffer<candidate> batch{query,true};
      report.batch_capacity=limits.batch_derivations<64?limits.batch_derivations:64;
      if(report.retained_derivations<report.batch_capacity)report.batch_capacity=report.retained_derivations;
      if(!report.batch_capacity||!batch.reserve(size_t(report.batch_capacity),err))return false;
      size_t next_product{};uint64_t next_index{};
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
          if(!root_tile(first,count))return false;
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
