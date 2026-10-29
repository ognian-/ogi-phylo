#include "rs_fold_internal.hpp"
#include "rs_envelope_internal.hpp"

namespace ogi_phylo {
bool rs_fold::envelopes(memory_budget& query,rs_envelope_limits limits,buffer<rs_envelope_row>& rows,
    rs_envelope_metrics& report,error& err) const noexcept {
  report={};
  if(!usable()){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS envelopes need a ready fold");}
  if(&query==storage_->memory_||&query==storage_->observation_owner_->memory_){report.status=rs_status::invalid;
    return fail(err,errc::invalid_graph,0,"RS envelopes need private query storage");}
  const auto& observed=observations();report.classes=observed.class_count();report.sites=observed.site_count();
  report.logical_leaves=observed.leaf_count();rs_envelope_detail::meter work{limits,report.work,report.cancelled,err};
  buffer<rs_envelope_row> ready{query};
  const bool completed=[&]() noexcept {
    if(!work.take())return false;
    if(!limits.tile_classes)return fail(err,errc::invalid_graph,0,"RS envelope tile width must be positive");
    if(report.classes>limits.max_classes)return fail(err,errc::resource_limit,report.classes,"RS envelope class limit reached");
    rs_envelope_detail::query grammar{query};const auto root=root_form();
    const bool prepared=prepare_envelope_query(&root,1,grammar,work);
    report.reachable_forms=grammar.metrics.reachable_forms;report.partitions=grammar.metrics.partitions;
    report.slots=grammar.metrics.slots;report.alternatives=grammar.metrics.alternatives;
    report.memo_hits=grammar.metrics.memo_hits;report.memo_probes=grammar.metrics.memo_probes;
    if(!prepared)return false;
    const auto width=report.classes<limits.tile_classes?report.classes:limits.tile_classes;uint64_t cells{};
    if(!width)return fail(err,errc::invalid_graph,0,"RS envelope observation domain has no classes");
    if(!checked_mul(grammar.nodes.size(),width,cells)||cells>__SIZE_MAX__||width>__SIZE_MAX__)
      return fail(err,errc::overflow,0,"RS envelope tile cell count overflows");
    buffer<rs_envelope_detail::message> messages{query,true};buffer<rs_envelope_detail::cost_row> inside{query,true};
    if(!messages.resize(size_t(cells),err)||!inside.resize(size_t(width),err))return false;
    report.max_tile_classes=width;
    if(limits.retain_rows){
      if(report.classes>__SIZE_MAX__)return fail(err,errc::overflow,0,"RS envelope root row span overflows");
      if(!ready.resize(size_t(report.classes),err))return false;
    }
    uint64_t relaxed_total{},inside_relaxation{},reference_adjustment{};
    for(uint64_t first=0;first<report.classes;){
      if(!work.take())return false;
      ++report.tiles;const auto remaining=report.classes-first;const auto count=remaining<width?remaining:width;
      if(!envelope_tile(observed,grammar,first,count,width,messages,inside,work,report.node_class_cells))return false;
      for(uint64_t column=0;column<count;++column){
        if(!work.take())return false;
        const auto class_id=first+column;const auto* cls=observed.class_info(class_id);
        if(!cls||cls->reference>3)return fail(err,errc::invalid_graph,class_id,"RS envelope class mapping is invalid");
        rs_envelope_row row{};row.class_id=class_id;row.representative_site=cls->representative_site;
        row.weight=cls->weight;row.reference=cls->reference;auto minimum=rs_envelope_infinity;
        for(unsigned a=0;a<4;++a){row.inside[a]=inside[size_t(column)].cost[a];if(row.inside[a]<minimum)minimum=row.inside[a];}
        if(minimum==rs_envelope_infinity)return fail(err,errc::invalid_graph,class_id,"RS envelope root has no feasible state");
        for(unsigned t=0;t<4;++t)if(!checked_add(minimum,uint64_t(row.inside[t]!=minimum),row.message[t])||row.message[t]==rs_envelope_infinity)
          return fail(err,errc::overflow,class_id,"RS envelope finite response overflows");
        uint64_t weighted{},weighted_inside{},weighted_adjustment{};
        if(!checked_mul(row.message[row.reference],row.weight,weighted)||!checked_mul(minimum,row.weight,weighted_inside)||
           !checked_mul(row.message[row.reference]-minimum,row.weight,weighted_adjustment)||
           !checked_add(relaxed_total,weighted,relaxed_total)||!checked_add(inside_relaxation,weighted_inside,inside_relaxation)||
           !checked_add(reference_adjustment,weighted_adjustment,reference_adjustment))
          return fail(err,errc::overflow,class_id,"RS envelope weighted relaxation overflows");
        if(limits.retain_rows){ready[size_t(class_id)]=row;query.note_copy(sizeof(row));}++report.classes_completed;
      }
      first+=count;
    }
    if(!work.take(0))return false;
    report.relaxed_total=relaxed_total;report.inside_relaxation=inside_relaxation;
    report.reference_closure_adjustment=reference_adjustment;return true;
  }();
  report.completed=completed;report.status=completed?rs_status::complete:
    err.code==errc::resource_limit?rs_status::incomplete:err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
  if(completed){if(limits.retain_rows)rows=static_cast<buffer<rs_envelope_row>&&>(ready);else rows.clear();report.rows_retained=limits.retain_rows;}
  return completed;
}
} // namespace ogi_phylo
