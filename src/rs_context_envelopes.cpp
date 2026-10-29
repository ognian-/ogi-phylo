#include "rs_context_owner.hpp"
#include "rs_context_internal.hpp"
#include "rs_fold_internal.hpp"
#include "rs_envelope_internal.hpp"

namespace ogi_phylo {
bool rs_context::envelopes_candidate_slot(const rs_fold& candidate,uint64_t partition,uint64_t slot,
    memory_budget& query,rs_envelope_limits limits,buffer<rs_context_envelope_row>& rows,
    rs_context_envelope_metrics& report,error& err) const noexcept {
  report={};report.root_partition=partition;report.root_slot=slot;
  if(!usable()||!candidate.usable()){report.status=rs_status::invalid;
    return fail(err,errc::invalid_graph,0,"RS contextual envelopes need ready context and grammar");}
  const auto& carrier=data_->carrier;
  if(&query==data_->memory||&query==carrier.storage_->memory_||&query==carrier.storage_->observation_owner_->memory_||
     &query==candidate.storage_->memory_||&query==candidate.storage_->observation_owner_->memory_){
    report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS contextual envelopes need private query storage");}
  report.classes=data_->rows.size();report.sites=carrier.observations().site_count();
  report.logical_leaves=carrier.observations().leaf_count();
  rs_envelope_detail::meter work{limits,report.work,report.cancelled,err};buffer<rs_context_envelope_row> ready{query};
  const bool completed=[&]() noexcept {
    if(!work.take())return false;
    if(!limits.tile_classes)return fail(err,errc::invalid_graph,0,"RS contextual envelope tile width must be positive");
    if(report.classes>limits.max_classes)return fail(err,errc::resource_limit,report.classes,"RS contextual envelope class limit reached");
    const rs_limits remaining_work{limits.work.max_work-report.work};
    const bool compatible=carrier.compatible_with(candidate,query,remaining_work,report.compatibility,err);
    report.work+=report.compatibility.work;
    if(limits.cancellation.stop_requested())report.cancelled=true;
    if(!compatible||!work.take(0))return false;
    if(!report.compatibility.compatible)return fail(err,errc::unsupported,0,"RS contextual grammar observation domain differs from carrier");
    rs_envelope_detail::query grammar{query};buffer<rs_form_ref> roots{query,true};uint64_t slot_leaves{};
    if(!candidate.envelope_slot_roots(partition,slot,grammar,roots,slot_leaves,work))return false;
    report.listed_alternatives=roots.size();
    const bool prepared=candidate.prepare_envelope_query(roots.data(),roots.size(),grammar,work);
    report.reachable_forms=grammar.metrics.reachable_forms;report.partitions=grammar.metrics.partitions;
    report.slots=grammar.metrics.slots;report.alternatives=grammar.metrics.alternatives;
    report.memo_hits=grammar.metrics.memo_hits;report.memo_probes=grammar.metrics.memo_probes;
    if(!prepared||!rs_envelope_detail::collect_members(grammar,work))return false;
    report.part_leaves=grammar.members.size();
    if(grammar.members.size()!=slot_leaves)return fail(err,errc::invalid_graph,slot,"RS contextual grammar leaves disagree with selected slot");
    if(grammar.members.size()!=data_->members.size())return fail(err,errc::unsupported,slot,"RS contextual grammar slot has a different logical clade");
    for(size_t i=0;i<grammar.members.size();++i){if(!work.take())return false;
      if(grammar.members[i]!=data_->members[i])return fail(err,errc::unsupported,slot,"RS contextual grammar slot has a different logical clade");}
    const auto width=report.classes<limits.tile_classes?report.classes:limits.tile_classes;uint64_t cells{};
    if(!width||!checked_mul(grammar.nodes.size(),width,cells)||cells>__SIZE_MAX__||width>__SIZE_MAX__)
      return fail(err,errc::overflow,0,"RS contextual envelope tile span overflows");
    buffer<rs_envelope_detail::message> messages{query,true};buffer<rs_envelope_detail::cost_row> inside{query,true};
    if(!messages.resize(size_t(cells),err)||!inside.resize(size_t(width),err))return false;
    report.max_tile_classes=width;
    if(limits.retain_rows){
      if(report.classes>__SIZE_MAX__)return fail(err,errc::overflow,0,"RS contextual envelope row span overflows");
      if(!ready.resize(size_t(report.classes),err))return false;
    }
    uint64_t contextual_relaxation{},inside_relaxation{},context_adjustment{};
    for(uint64_t first=0;first<report.classes;){
      if(!work.take())return false;
      ++report.tiles;const auto remaining=report.classes-first;const auto count=remaining<width?remaining:width;
      if(!candidate.envelope_tile(carrier.observations(),grammar,first,count,width,messages,inside,work,report.node_class_cells))return false;
      for(uint64_t column=0;column<count;++column){
        if(!work.take())return false;
        const auto class_id=first+column;const auto& context=data_->rows[size_t(class_id)];
        rs_context_envelope_row row{};row.class_id=class_id;row.representative_site=context.representative_site;
        row.weight=context.weight;row.reference=context.reference;uint64_t minimum=rs_envelope_infinity,best=rs_envelope_infinity;
        // These are RAW inside envelopes. D already accounts for the cut edge;
        // joining the across-edge message here would count that edge twice.
        for(unsigned a=0;a<4;++a){if(!work.take())return false;
          row.inside[a]=inside[size_t(column)].cost[a];if(row.inside[a]<minimum)minimum=row.inside[a];
          uint64_t cost{};if(!rs_context_detail::sum_cost(row.inside[a],context.incoming[a],cost,err))return false;
          if(cost<best)best=cost;
        }
        if(minimum==rs_envelope_infinity||best==rs_envelope_infinity||best<minimum)
          return fail(err,errc::invalid_graph,class_id,"RS contextual grammar has no valid response");
        row.contextual_cost=best;
        for(unsigned t=0;t<4;++t)if(!checked_add(minimum,uint64_t(row.inside[t]!=minimum),row.message[t])||row.message[t]==rs_envelope_infinity)
          return fail(err,errc::overflow,class_id,"RS contextual grammar message overflows");
        uint64_t weighted{},weighted_inside{},weighted_adjustment{};
        if(!checked_mul(best,row.weight,weighted)||!checked_mul(minimum,row.weight,weighted_inside)||
           !checked_mul(best-minimum,row.weight,weighted_adjustment)||!checked_add(contextual_relaxation,weighted,contextual_relaxation)||
           !checked_add(inside_relaxation,weighted_inside,inside_relaxation)||!checked_add(context_adjustment,weighted_adjustment,context_adjustment))
          return fail(err,errc::overflow,class_id,"RS contextual weighted relaxation overflows");
        if(limits.retain_rows){ready[size_t(class_id)]=row;query.note_copy(sizeof(row));}++report.classes_completed;
      }
      first+=count;
    }
    if(!work.take(0))return false;
    report.contextual_relaxation=contextual_relaxation;report.inside_relaxation=inside_relaxation;
    report.context_adjustment=context_adjustment;return true;
  }();
  report.completed=completed;report.status=completed?rs_status::complete:
    err.code==errc::resource_limit?rs_status::incomplete:err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
  if(completed){if(limits.retain_rows)rows=static_cast<buffer<rs_context_envelope_row>&&>(ready);else rows.clear();report.rows_retained=limits.retain_rows;}
  return completed;
}
} // namespace ogi_phylo
