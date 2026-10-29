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
  rs_envelope_detail::meter work{kernel_limits,report.work,report.cancelled,err};uint64_t best_score{},selected{};
  const bool completed=[&]() noexcept {
    if(!work.take())return false;
    if(output.root_boundary.storage||output.root_boundary.genome.id||output.root_boundary.genome.count)
      return fail(err,errc::unsupported,0,"RS contextual joint search keeps the original fixed-reference UA");
    if(!limits.tile_classes)return fail(err,errc::invalid_graph,0,"RS contextual joint tile width must be positive");
    if(report.classes>limits.max_classes)return fail(err,errc::resource_limit,report.classes,"RS contextual joint class limit reached");
    const rs_limits compatibility_limits{limits.work.max_work-report.work};
    const bool compatible=carrier.compatible_with(candidate,query,compatibility_limits,report.compatibility,err);
    report.work+=report.compatibility.work;if(limits.cancellation.stop_requested())report.cancelled=true;
    if(!compatible||!work.take(0))return false;
    if(!report.compatibility.compatible)return fail(err,errc::unsupported,0,"RS contextual joint observations differ from carrier");
    // Only scalar candidate totals survive a tile; all search scratch retires
    // before one full carrier splice and the independent fixed verification.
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
      buffer<uint64_t> totals{query,true};buffer<rs_envelope_detail::message> plane{query,true};buffer<rs_envelope_detail::cost_row> inside{query,true};
      if(!totals.resize(size_t(report.candidates),err)||!plane.resize(size_t(cells),err)||!inside.resize(size_t(width),err))return false;
      totals[0]=data_->metrics.identity_total;report.max_tile_classes=width;
      for(uint64_t first=0;first<report.classes;){
        if(!work.take())return false;
        ++report.tiles;const auto remaining=report.classes-first;const auto count=remaining<width?remaining:width;
        if(!candidate.envelope_tile(carrier.observations(),grammar,first,count,width,plane,inside,work,report.node_class_cells))return false;
        for(size_t alternative=0;alternative<grammar.seeds.size();++alternative){
          for(uint64_t column=0;column<count;++column){
            if(!work.take())return false;
            if(!checked_add(report.class_candidate_cells,1,report.class_candidate_cells))
              return fail(err,errc::overflow,0,"RS contextual joint candidate/class counter overflows");
            const auto class_id=first+column;const auto& context=data_->rows[size_t(class_id)];rs_envelope_detail::cost_row raw{};
            if(!candidate.envelope_inside_row(carrier.observations(),grammar,grammar.seeds[alternative],class_id,column,width,plane,raw,work))return false;
            auto best=rs_envelope_infinity;
            for(unsigned a=0;a<4;++a){if(!work.take())return false;uint64_t cost{};
              if(!rs_context_detail::sum_cost(raw.cost[a],context.incoming[a],cost,err))return false;
              if(cost<best)best=cost;
            }
            if(best==rs_envelope_infinity)return fail(err,errc::invalid_graph,class_id,"RS contextual joint candidate has no feasible state");
            uint64_t weighted{};if(!checked_mul(best,context.weight,weighted)||!checked_add(totals[alternative+1],weighted,totals[alternative+1]))
              return fail(err,errc::overflow,class_id,"RS contextual joint weighted total overflows");
          }
        }
        report.classes_completed+=count;first+=count;
      }
      report.candidates_scored=report.candidates;best_score=totals[0];selected=0;
      for(uint64_t i=1;i<report.candidates;++i){if(!work.take())return false;
        if(totals[size_t(i)]<best_score){best_score=totals[size_t(i)];selected=i;}}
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
    if(report.verification.score!=best_score)return fail(err,errc::invalid_graph,selected,"RS contextual whole-carrier verification disagrees");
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
