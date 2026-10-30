#include "rs_context_owner.hpp"
#include "rs_context_internal.hpp"
#include "rs_fold_internal.hpp"
#include "rs_envelope_internal.hpp"

namespace ogi_phylo {
bool rs_context::optimize_candidate_slot(const rs_fold& candidate,uint64_t partition,uint64_t slot,
    rs_fold& destination,const load_options& output,memory_budget& query,rs_joint_limits limits,
    rs_context_joint_metrics& report,error& err) const noexcept {
  report={};report.root_partition=partition;report.root_slot=slot;
  if(destination.attempted_){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS contextual output initialized twice");}
  destination.attempted_=true;
  if(!usable()||!candidate.usable()){report.status=rs_status::invalid;
    return fail(err,errc::invalid_graph,0,"RS contextual joint search needs ready context and grammar");}
  const auto& carrier=data_->carrier;
  if(!output.memory||output.memory==&query||output.memory==data_->memory||&query==data_->memory||
     output.memory==carrier.storage_->memory_||output.memory==carrier.storage_->observation_owner_->memory_||
     &query==carrier.storage_->memory_||&query==carrier.storage_->observation_owner_->memory_||
     output.memory==candidate.storage_->memory_||output.memory==candidate.storage_->observation_owner_->memory_||
     &query==candidate.storage_->memory_||&query==candidate.storage_->observation_owner_->memory_){
    report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS contextual joint search needs private output and query budgets");}
  report.classes=data_->rows.size();report.sites=carrier.observations().site_count();report.logical_leaves=carrier.observations().leaf_count();
  rs_envelope_limits kernel_limits{.work=limits.work,.max_classes=limits.max_classes,.tile_classes=limits.tile_classes,
    .cancellation=limits.cancellation,.retain_rows=false};
  rs_envelope_detail::meter work{kernel_limits,report.work,report.cancelled,err};uint64_t best_score{},best_ua{},selected{};
  const bool completed=[&]() noexcept {
    if(!work.take())return false;
    if(output.root_boundary.storage||output.root_boundary.genome.id||output.root_boundary.genome.count)
      return fail(err,errc::unsupported,0,"RS contextual joint search keeps the original fixed-reference UA");
    if(!limits.tile_classes)return fail(err,errc::invalid_graph,0,"RS contextual joint tile width must be positive");
    if(!limits.context_batch_candidates)return fail(err,errc::invalid_graph,0,"RS contextual batch width must be positive");
    if(report.classes>limits.max_classes)return fail(err,errc::resource_limit,report.classes,"RS contextual joint class limit reached");
    const rs_limits compatibility_limits{limits.work.max_work-report.work};
    const bool compatible=carrier.compatible_with(candidate,query,compatibility_limits,report.compatibility,err);
    report.work+=report.compatibility.work;if(limits.cancellation.stop_requested())report.cancelled=true;
    if(!compatible||!work.take(0))return false;
    if(!report.compatibility.compatible)return fail(err,errc::unsupported,0,"RS contextual joint observations differ from carrier");
    // Only bounded scalar batches survive a tile. Search scratch retires
    // before the final carrier splice and independent TOTAL/UA verification.
    const bool searched=[&]() noexcept {
      rs_envelope_detail::query grammar{query};buffer<rs_form_ref> roots{query,true};uint64_t slot_leaves{};
      if(!candidate.envelope_slot_roots(partition,slot,grammar,roots,slot_leaves,work))return false;
      report.listed_alternatives=roots.size();
      if(!checked_add(report.listed_alternatives,1,report.candidates)||report.candidates>limits.max_derivations)
        return fail(err,errc::resource_limit,limits.max_derivations,"RS contextual joint identity-plus-listed candidate limit reached");
      const bool prepared=candidate.prepare_envelope_query(roots.data(),roots.size(),grammar,work);
      report.reachable_forms=grammar.metrics.reachable_forms;report.partitions=grammar.metrics.partitions;
      report.slots=grammar.metrics.slots;report.alternatives=grammar.metrics.alternatives;
      report.memo_hits=grammar.metrics.memo_hits;report.memo_probes=grammar.metrics.memo_probes;
      if(!prepared||!rs_envelope_detail::collect_members(grammar,work)||!candidate.validate_fixed_envelope(grammar,*output.memory,work))return false;
      report.part_leaves=grammar.members.size();
      if(grammar.members.size()!=slot_leaves||grammar.seeds.size()!=roots.size())
        return fail(err,errc::invalid_graph,slot,"RS contextual joint selected language metadata is invalid");
      if(grammar.members.size()!=data_->members.size())return fail(err,errc::unsupported,slot,"RS contextual joint slot has a different logical clade");
      for(size_t i=0;i<grammar.members.size();++i){if(!work.take())return false;
        if(grammar.members[i]!=data_->members[i])return fail(err,errc::unsupported,slot,"RS contextual joint slot has a different logical clade");}
      const auto width=report.classes<limits.tile_classes?report.classes:limits.tile_classes;uint64_t cells{};
      if(!width||!checked_mul(grammar.nodes.size(),width,cells)||cells>__SIZE_MAX__||width>__SIZE_MAX__||report.candidates>__SIZE_MAX__)
        return fail(err,errc::overflow,0,"RS contextual joint scratch span overflows");
      const auto identity_begin=report.work;
      const bool identity_checked=[&]() noexcept {
        if(!work.take())return false;
        rs_score_metrics identity{};
        const bool scored=carrier.score({limits.work.max_work-report.work},identity,err,&query);
        report.work+=identity.work;report.identity_score_work=identity.work;
        if(scored&&!checked_mul(identity.nodes,identity.classes,report.identity_node_class_cells))
          return fail(err,errc::overflow,0,"RS contextual identity coverage overflows");
        if(!scored||!work.take(0))return false;
        if(identity.score!=data_->metrics.identity_total||identity.ua_score!=data_->metrics.baseline_ua)
          return fail(err,errc::invalid_graph,0,"RS contextual identity TOTAL/UA verification disagrees");
        best_score=identity.score;best_ua=identity.ua_score;selected=0;
        ++report.identity_verifications;++report.candidates_scored;return true;
      }();
      report.identity_work=report.work-identity_begin;
      if(!identity_checked)return false;
      const auto verify_incumbent=[&](uint64_t ordinal,uint64_t total,uint64_t& ua) noexcept {
        const auto begin=report.work,baseline=output.memory->current();rs_joint_metrics staged{};uint64_t verified_ua{};
        const bool verified=[&]() noexcept {
          if(!work.take())return false;
          ++report.incumbent_attempts;
          rs_fold temporary{};
          if(!temporary.materialize_context_choice(carrier,data_->metrics.cut,candidate,partition,slot,ordinal,
              output,query,work,staged,err)||!work.take(0))return false;
          rs_score_metrics verification{};
          const bool scored=temporary.score({limits.work.max_work-report.work},verification,err,&query);
          report.work+=verification.work;report.incumbent_score_work+=verification.work;
          uint64_t complete_cells{};
          if(scored&&(!checked_mul(verification.nodes,verification.classes,complete_cells)||
             !checked_add(report.incumbent_node_class_cells,complete_cells,report.incumbent_node_class_cells)))
            return fail(err,errc::overflow,ordinal,"RS contextual incumbent coverage overflows");
          if(!scored||!work.take(0))return false;
          if(verification.score!=total)return fail(err,errc::invalid_graph,ordinal,"RS contextual incumbent TOTAL verification disagrees");
          verified_ua=verification.ua_score;return true;
        }();
        report.incumbent_work+=report.work-begin;
        uint64_t nodes{},copies{};
        const bool accounted=checked_add(report.incumbent_materialized_nodes,staged.materialized_nodes,nodes)&&
          checked_add(report.incumbent_topology_copy_bytes,staged.topology_copy_bytes,copies);
        // Temporary destruction precedes this check on every success/failure;
        // unrelated existing allocations in the output budget remain intact.
        if(output.memory->current()!=baseline)return fail(err,errc::invalid_graph,ordinal,"RS contextual temporary did not retire owned storage");
        if(!accounted)return fail(err,errc::overflow,ordinal,"RS contextual incumbent accounting overflows");
        report.incumbent_materialized_nodes=nodes;report.incumbent_topology_copy_bytes=copies;
        if(!verified||!work.take(0))return false;
        ua=verified_ua;++report.incumbents_verified;return true;
      };
      enum class candidate_state {failure,active,full,nonimproving};
      struct candidate_total {uint64_t ordinal{},total{};candidate_state state{candidate_state::failure};};
      const auto requested=limits.context_batch_candidates<64?limits.context_batch_candidates:uint64_t{64};
      const auto capacity=report.listed_alternatives<requested?report.listed_alternatives:requested;
      buffer<candidate_total> batch{query,true};
      const auto batch_bytes=query.scratch_current();
      if(!work.take(capacity)||!batch.resize(size_t(capacity),err))return false;
      report.batch_capacity=capacity;report.batch_capacity_bytes=query.scratch_current()-batch_bytes;
      buffer<rs_envelope_detail::message> plane{query,true};buffer<rs_envelope_detail::cost_row> inside{query,true};
      if(!plane.resize(size_t(cells),err)||!inside.resize(size_t(width),err))return false;
      report.max_tile_classes=width;
      for(uint64_t next=1;next<report.candidates;){
        if(!work.take())return false;
        ++report.batches;const auto remaining_candidates=report.candidates-next;
        const auto used=remaining_candidates<capacity?remaining_candidates:capacity;
        for(uint64_t i=0;i<used;++i){
          if(!work.take())return false;
          batch[size_t(i)]={next+i,0,candidate_state::active};
        }
        for(uint64_t first=0;first<report.classes;){
          if(!work.take())return false;
          ++report.tiles;const auto remaining=report.classes-first,count=remaining<width?remaining:width,processed=first+count;
          if(!candidate.envelope_tile(carrier.observations(),grammar,first,count,width,plane,inside,work,report.node_class_cells))return false;
          bool active{};
          for(uint64_t i=0;i<used;++i){
            if(!work.take())return false;
            auto& value=batch[size_t(i)];if(value.state!=candidate_state::active)continue;
            if(limits.context_candidate_completion)++report.candidate_completion_tiles;
            for(uint64_t column=0;column<count;++column){
              if(!work.take())return false;
              if(!checked_add(report.class_candidate_cells,1,report.class_candidate_cells))
                return fail(err,errc::overflow,0,"RS contextual joint candidate/class counter overflows");
              const auto class_id=first+column;const auto& context=data_->rows[size_t(class_id)];rs_envelope_detail::cost_row raw{};
              // RAW I joins incoming D: D already contains the cut edge and UA.
              // Attached M loses raw-I values and would add the cut edge twice.
              if(!candidate.envelope_inside_row(carrier.observations(),grammar,grammar.seeds[size_t(value.ordinal-1)],
                  class_id,column,width,plane,raw,work))return false;
              auto best=rs_envelope_infinity;
              for(unsigned a=0;a<4;++a){
                if(!work.take())return false;
                uint64_t cost{};
                if(!rs_context_detail::sum_cost(raw.cost[a],context.incoming[a],cost,err))return false;
                if(cost<best)best=cost;
              }
              if(best==rs_envelope_infinity)return fail(err,errc::invalid_graph,class_id,"RS contextual joint candidate has no feasible state");
              uint64_t weighted{};
              if(!checked_mul(best,context.weight,weighted)||!checked_add(value.total,weighted,value.total))
                return fail(err,errc::overflow,class_id,"RS contextual joint weighted total overflows");
            }
            if(!work.take(0))return false;
            if(processed==report.classes){value.state=candidate_state::full;++report.candidates_scored;}
            else if(limits.context_candidate_completion){
              if(!work.take())return false;
              const bool reject=value.total>=best_score;
              if(!work.take(0))return false;
              ++report.candidate_checks;
              if(reject){
                const auto skipped=report.classes-processed,skipped_tiles=skipped/width+uint64_t(skipped%width!=0);
                uint64_t rejected{},rejected_cells{},skipped_classes_total{},skipped_tiles_total{};
                if(!checked_add(report.candidates_rejected,1,rejected)||
                   !checked_add(report.candidate_rejected_class_cells,processed,rejected_cells)||
                   !checked_add(report.candidate_skipped_classes,skipped,skipped_classes_total)||
                   !checked_add(report.candidate_skipped_tiles,skipped_tiles,skipped_tiles_total))
                  return fail(err,errc::overflow,value.ordinal,"RS contextual rejection counters overflow");
                report.candidates_rejected=rejected;report.candidate_rejected_class_cells=rejected_cells;
                report.candidate_skipped_classes=skipped_classes_total;report.candidate_skipped_tiles=skipped_tiles_total;
                value.state=candidate_state::nonimproving;value.total=0;
              }
            }
            if(value.state==candidate_state::active)active=true;
          }
          if(processed>report.classes_completed)report.classes_completed=processed;
          first=processed;if(!active)break;
        }
        // The UB stayed fixed throughout this batch. Apply only independently
        // verified strict improvements now, in the original listed order.
        for(uint64_t i=0;i<used;++i){
          if(!work.take())return false;
          const auto& value=batch[size_t(i)];
          if(value.state==candidate_state::active||value.state==candidate_state::failure)
            return fail(err,errc::invalid_graph,value.ordinal,"RS contextual candidate remains partial");
          if(value.state!=candidate_state::full||value.total>=best_score)continue;
          uint64_t ua{};
          if(!verify_incumbent(value.ordinal,value.total,ua))return false;
          best_score=value.total;best_ua=ua;selected=value.ordinal;
        }
        next+=used;
      }
      return work.take(0);
    }();
    if(!searched||!work.take(0))return false;
    rs_joint_metrics materialization{};
    const bool materialized=destination.materialize_context_choice(carrier,data_->metrics.cut,candidate,partition,slot,selected,
        output,query,work,materialization,err);
    report.materialized_nodes=materialization.materialized_nodes;report.materialized_partitions=materialization.materialized_partitions;
    report.materialized_slots=materialization.materialized_slots;report.materialized_alternatives=materialization.materialized_alternatives;
    report.materialized_clade_members=materialization.materialized_clade_members;report.topology_copy_bytes=materialization.topology_copy_bytes;
    if(!materialized||!work.take(0))return false;
    const rs_limits verification_limits{limits.work.max_work-report.work};
    const bool verified=destination.score(verification_limits,report.verification,err,&query);
    report.work+=report.verification.work;if(limits.cancellation.stop_requested())report.cancelled=true;
    if(!verified||!work.take(0))return false;
    if(report.verification.score!=best_score||report.verification.ua_score!=best_ua)
      return fail(err,errc::invalid_graph,selected,"RS contextual whole-carrier TOTAL/UA verification disagrees");
    report.baseline_total=data_->metrics.identity_total;report.score=best_score;report.ua_score=report.verification.ua_score;
    report.selected_candidate=selected;report.selected_identity=selected==0;report.improved=best_score<report.baseline_total;return true;
  }();
  report.prepared=completed;report.completed=completed;report.optimal=completed;report.verified=completed;
  report.status=completed?rs_status::complete:err.code==errc::resource_limit?rs_status::incomplete:
    err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
  if(!completed){
    if(destination.storage_){destination.storage_->ready_=false;destination.storage_->metrics_.prepared=false;destination.storage_->metrics_.status=report.status;}
    report.baseline_total=0;report.score=0;report.ua_score=0;report.verification.score=0;report.verification.ua_score=0;
    report.verification.completed=false;if(report.verification.prepared)report.verification.status=report.status;
  }
  return completed;
}
} // namespace ogi_phylo
