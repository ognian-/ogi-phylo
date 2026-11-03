#include <ogi_phylo/larch3_workspace.hpp>

namespace ogi_phylo::larch3 {
namespace {
struct timer {
  uint64_t& elapsed;uint64_t start{clock_ns()};
  ~timer(){elapsed=clock_ns()-start;}
};
resident_sample_budget metrics(const memory_budget& memory) noexcept {
  return {memory.limit(),memory.current(),memory.peak(),memory.scratch_peak(),
    memory.allocation_count(),memory.tracked_copy_bytes()};
}
load_options options_for(memory_budget& memory,const graph& source,const workspace_options& options) noexcept {
  return {.memory=&memory,.storage=options.storage,.workers=options.workers,
    .max_nodes=options.max_nodes,.max_edges=options.max_edges,
    .root_boundary={&source.genome_storage,source.nodes[source.root].genome}};
}
}

bool workspace::score_histogram(object_handle source_handle,record_histogram_limits limits,
    record_histogram_consumer consumer,resident_record_histogram_report& report,error& err) noexcept {
  report={};timer elapsed{report.total_ns};report.source=source_handle;
  const auto* source=graph_view(source_handle,err);if(!source)return false;
  if(objects_[source_handle.slot].kind==object_kind::anchored_fragment)
    return fail(err,errc::unsupported,0,"score histogram requires a complete graph, not an anchored fragment");
  if(!source->finalized||!source->memory||source->root>=source->nodes.size()||
     source->nodes.size()>options_.max_nodes||source->edges.size()>options_.max_edges)
    return fail(err,errc::resource_limit,0,"score-histogram source exceeds workspace graph bounds");
  if(!limits.max_support||!limits.max_work)
    return fail(err,errc::invalid_graph,0,"score histogram needs positive SUPPORT and WORK limits");
  if(limits.max_support>__SIZE_MAX__/sizeof(record_score_count))
    return fail(err,errc::overflow,0,"score histogram support row span overflows");
  if(!options_.workers||options_.workers>64||
     !options_.controller_bytes||!options_.score_bytes||
     (options_.storage!=storage_backend::chain&&options_.storage!=storage_backend::cdra))
    return fail(err,errc::resource_limit,0,"invalid score-histogram support/work/controller/query plan");
  workspace_snapshot inventory{};
  if(!list_objects(inventory,err))return false;
  uint64_t reserved{};
  if(!checked_add(inventory.reserved_bytes,options_.controller_bytes,reserved)||
     !checked_add(reserved,options_.score_bytes,reserved))
    return fail(err,errc::overflow,0,"score-histogram aggregate reservation overflows");
  report.reserved_bytes=reserved;
  if(reserved>options_.aggregate_bytes)
    return fail(err,errc::resource_limit,0,"score-histogram private limits exceed aggregate capacity");
  if(options_.cancellation.stop_requested()){
    report.cancelled=true;
    return fail(err,errc::unsupported,0,"score-histogram analysis cancelled at a synchronous boundary");
  }
  memory_budget controller{options_.controller_bytes},query{options_.score_bytes};
  const bool completed=[&]() noexcept {
    minimum_mutation_plan plan{};buffer<record_score_count> rows{query};
    report.attempted=true;
    if(!plan.initialize(*source,options_for(controller,*source,options_),report.preparation,err,options_.cancellation)){
      report.cancelled=report.preparation.cancelled;return false;
    }
    if(!plan.score_histogram(rows,options_for(query,*source,options_),limits,report.analysis,err,options_.cancellation)){
      report.cancelled=report.analysis.cancelled;return false;
    }
    // Analysis completes before synchronous delivery. A consumer may copy a
    // prefix; its failure still retires this private table and both budgets.
    report.analyzed=true;
    if(consumer.row)for(size_t i=0;i<rows.size();++i){
      if(!consumer.row(consumer.user,rows[i],err)){
        if(err.code==errc::none)fail(err,errc::io,i,"score-histogram row consumer failed");
        return false;
      }
      ++report.rows_emitted;
    }
    return true;
  }();
  report.controller=metrics(controller);report.score=metrics(query);
  report.completed=completed;return completed;
}
} // namespace ogi_phylo::larch3
