#pragma once
#include <ogi_phylo/larch3_merger_enrichment.hpp>
#include <ogi_phylo/native_witness.hpp>
#include "larch3_productive_checkpoint.hpp"
#include "staged_graph_output.hpp"

namespace ogi_phylo::larch3::detail {
inline native_dag_chart_budget enrichment_budget(const memory_budget& memory) noexcept {
  return {memory.limit(),memory.current(),memory.peak(),memory.scratch_peak(),memory.allocation_count(),memory.tracked_copy_bytes()};
}
inline void observe_enrichment_output(void* context,staged_graph_observation phase,const memory_budget& memory) noexcept {
  auto& out=*static_cast<native_dag_chart_budget*>(context);
  if(phase==staged_graph_observation::after_graph_cleanup)out.current_bytes=memory.current();else out=enrichment_budget(memory);
}
// Producer checkpoints are already published/whole-verified, but can retain
// terminal observation tape in addition to scored transitions. Every captured
// topology is freshly assigned and verified in the inactive keeper stage.
// Two explicit provider caps cover replacement coexistence; failure destroys
// only the candidate while the old best remains alive. No per-proposal graph.
class ordinary_best_keeper {
  staged_graph_output first_,second_;
  memory_budget query_;
  resident_ordinary_best_report& report_;
  load_options options_{};
  fitch_options assignment_{};
  byte_view reference_id_{},reference_sequence_{};
  unsigned active_{2};
 public:
  ordinary_best_keeper(memory_budget& main,uint64_t checkpoint_bytes,uint64_t query_bytes,
      storage_backend storage,uint64_t nodes,uint64_t edges,byte_view reference_id,byte_view reference_sequence,
      resident_ordinary_best_report& report,fitch_options assignment) noexcept
      :first_{main,{&report.checkpoints[0],observe_enrichment_output}},
       second_{main,{&report.checkpoints[1],observe_enrichment_output}},query_{query_bytes},report_{report},
       assignment_{assignment},reference_id_{reference_id},reference_sequence_{reference_sequence}{
    options_={.storage=storage,.workers=1,.max_nodes=nodes,.max_edges=edges};
    report_.checkpoint_limit_bytes=checkpoint_bytes;
  }
  ~ordinary_best_keeper(){first_.clear();second_.clear();report_.query=enrichment_budget(query_);}
  const graph* best() const noexcept {return active_==0?first_.value():active_==1?second_.value():nullptr;}
  bool restore_snapshot(graph& snapshot,error& err) noexcept {
    return restore_native_reference_id(snapshot,reference_id_,reference_sequence_,query_,err);
  }
  bool seed_prior(const graph& source,const graph& prior,const fitch_options& algorithm,error& err) noexcept {
    const auto started=clock_ns();const auto next=active_==0?1u:0u;
    auto& candidate=next?second_:first_;candidate.clear();
    uint64_t total{},ua{};
    const bool okay=[&]() noexcept {
      if(!check_native_observations(source,prior,query_,err)||!candidate.create(report_.checkpoint_limit_bytes,err))return false;
      tree_fitch whole;auto query_options=options_;query_options.memory=&query_;
      auto output_options=options_;output_options.memory=candidate.budget();
      fitch_metrics assigned{};fitch_validation_metrics verified{};
      if(!whole.initialize(prior,query_options,err)||
         !whole.reassign(*candidate.value(),output_options,algorithm,assigned,err)||
         !whole.verify(*candidate.value(),query_options,algorithm,err,&verified)||
         !native_tree_records(*candidate.value(),total,ua,err))return false;
      if(total!=assigned.score||ua!=assigned.ua_score||total!=verified.score||ua!=verified.ua_score)
        return fail(err,errc::invalid_graph,0,"fresh previous incumbent records and whole verification differ");
      return check_native_observations(source,*candidate.value(),query_,err)&&
        restore_native_reference_id(*candidate.value(),reference_id_,reference_sequence_,query_,err);
    }();
    report_.clone_ns+=clock_ns()-started;
    if(!okay){candidate.clear();report_.failed=true;report_.problem=err;return false;}
    report_.incumbent_verified=true;
    if(report_.available&&total>=report_.total){candidate.clear();return true;}
    const auto old=active_;active_=next;
    report_.available=true;report_.total=total;report_.actual_ua=ua;
    report_.stage=0;report_.sample_id=__UINT64_MAX__;
    report_.from_endpoint=false;report_.from_incumbent=true;++report_.replacements;
    if(old==0)first_.clear();else if(old==1)second_.clear();return true;
  }
  bool accept(const graph& source,const productive_checkpoint& checkpoint,error& err) noexcept {
    if(checkpoint.kind==productive_checkpoint_kind::baseline)++report_.baselines_seen;
    else if(checkpoint.kind==productive_checkpoint_kind::endpoint)++report_.endpoints_seen;
    if(report_.available&&checkpoint.total>=report_.total)return true;
    const auto started=clock_ns();const auto next=active_==0?1u:0u;
    auto& candidate=next?second_:first_;candidate.clear();
    uint64_t total{},ua{};
    const bool okay=[&]() noexcept {
      if(!candidate.create(report_.checkpoint_limit_bytes,err))return false;
      tree_fitch whole;auto query_options=options_;query_options.memory=&query_;
      auto output_options=options_;output_options.memory=candidate.budget();
      fitch_metrics assigned{};fitch_validation_metrics verified{};
      if(!whole.initialize(source,query_options,err)||
         !whole.reassign(*candidate.value(),output_options,assignment_,assigned,err)||
         !whole.verify(*candidate.value(),query_options,assignment_,err,&verified)||
         !native_tree_records(*candidate.value(),total,ua,err))return false;
      if(total!=assigned.score||ua!=assigned.ua_score||total!=verified.score||ua!=verified.ua_score)
        return fail(err,errc::invalid_graph,checkpoint.sample_id,"fresh ordinary checkpoint records and whole verification differ");
      if(total!=checkpoint.total)return fail(err,errc::invalid_graph,total,
        checkpoint.kind==productive_checkpoint_kind::baseline?"ordinary baseline fresh TOTAL differs from receipt":
        checkpoint.kind==productive_checkpoint_kind::endpoint?"ordinary endpoint fresh TOTAL differs from receipt":
        "ordinary incumbent fresh TOTAL differs from receipt");
      // Reassignment can select another equally optimal ancestral labeling.
      // Preserve the producer receipt, and retain this checked owner's actual UA.
      return check_native_observations(source,*candidate.value(),query_,err)&&
        restore_native_reference_id(*candidate.value(),reference_id_,reference_sequence_,query_,err);
    }();
    report_.clone_ns+=clock_ns()-started;
    if(!okay){candidate.clear();report_.failed=true;report_.problem=err;return false;}
    const auto old=active_;active_=next;
    report_.available=true;report_.total=total;report_.actual_ua=ua;
    report_.stage=checkpoint.stage;report_.sample_id=checkpoint.sample_id;
    report_.from_endpoint=checkpoint.kind==productive_checkpoint_kind::endpoint;
    report_.from_incumbent=checkpoint.kind==productive_checkpoint_kind::incumbent;++report_.replacements;
    if(old==0)first_.clear();else if(old==1)second_.clear();return true;
  }
  static bool receive(void* context,const graph& source,const productive_checkpoint& checkpoint,error& err) noexcept {
    return static_cast<ordinary_best_keeper*>(context)->accept(source,checkpoint,err);
  }
};
} // namespace ogi_phylo::larch3::detail
