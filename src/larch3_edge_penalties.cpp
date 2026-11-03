#include <ogi_phylo/larch3_workspace.hpp>

namespace ogi_phylo::larch3 {
namespace {
struct timer {
  uint64_t& elapsed;uint64_t start{clock_ns()};
  ~timer(){elapsed=clock_ns()-start;}
};
resident_sample_budget budget_metrics(const memory_budget& memory) noexcept {
  return {memory.limit(),memory.current(),memory.peak(),memory.scratch_peak(),
    memory.allocation_count(),memory.tracked_copy_bytes()};
}
bool source_plan(const graph& source,object_kind kind,const workspace_options& options,error& err) noexcept {
  if(kind==object_kind::anchored_fragment)
    return fail(err,errc::unsupported,0,"edge penalties require a complete graph, not an anchored fragment");
  if(!source.finalized||!source.memory||source.root>=source.nodes.size()||
     source.nodes.size()>options.max_nodes||source.edges.size()>options.max_edges)
    return fail(err,errc::resource_limit,0,"edge-penalty source exceeds workspace graph bounds");
  if(!options.workers||options.workers>64||!options.controller_bytes||!options.score_bytes||
     (options.storage!=storage_backend::chain&&options.storage!=storage_backend::cdra))
    return fail(err,errc::resource_limit,0,"invalid edge-penalty worker/controller/query plan");
  return true;
}
bool reserve(const workspace_snapshot& inventory,const workspace_options& options,bool output,
             resident_edge_penalty_report& report,error& err) noexcept {
  uint64_t total{};
  if(!checked_add(inventory.reserved_bytes,options.controller_bytes,total)||
     !checked_add(total,options.score_bytes,total)||(output&&!checked_add(total,options.output_bytes,total)))
    return fail(err,errc::overflow,0,"edge-penalty aggregate reservation overflows");
  report.reserved_bytes=total;
  return total<=options.aggregate_bytes||fail(err,errc::resource_limit,0,"edge-penalty private limits exceed aggregate capacity");
}
load_options graph_options(memory_budget& memory,const graph& source,const workspace_options& options) noexcept {
  return {.memory=&memory,.storage=options.storage,.workers=options.workers,
    .max_nodes=options.max_nodes,.max_edges=options.max_edges,
    .root_boundary={&source.genome_storage,source.nodes[source.root].genome}};
}
bool emit_rows(const graph& source,const buffer<record_edge_score>& rows,edge_penalty_consumer consumer,
               resident_edge_penalty_report& report,error& err) noexcept {
  if(rows.size()!=source.edges.size())return fail(err,errc::invalid_graph,0,"edge-penalty row count disagrees with source");
  if(!consumer.row)return true;
  for(size_t i=0;i<rows.size();++i){
    const resident_edge_penalty_row row{uint64_t(i),source.edges[i].source_id,rows[i]};
    if(!consumer.row(consumer.user,row,err)){
      if(err.code==errc::none)fail(err,errc::io,i,"edge-penalty row consumer failed");
      return false;
    }
    ++report.rows_emitted;
  }
  return true;
}
struct private_output {
  memory_budget& main;resident_edge_penalty_report& report;
  memory_budget* budget{};graph* value{};
  ~private_output(){clear();}
  bool create(uint64_t limit,error& err) noexcept {
    auto* allocation=main.allocate(sizeof(memory_budget),err);if(!allocation)return false;
    budget=::new(allocation)memory_budget{limit};
    allocation=main.allocate(sizeof(graph),err);if(!allocation)return false;
    value=::new(allocation)graph{};return true;
  }
  void clear() noexcept {
    if(value){value->~graph();main.deallocate(value);value=nullptr;}
    if(budget){
      report.output=budget_metrics(*budget);budget->~memory_budget();main.deallocate(budget);budget=nullptr;
    }
  }
  void release() noexcept {report.output=budget_metrics(*budget);value=nullptr;budget=nullptr;}
};
}

bool workspace::edge_penalties(object_handle source_handle,edge_penalty_consumer consumer,
    resident_edge_penalty_report& report,error& err) noexcept {
  report={};timer elapsed{report.total_ns};report.source=source_handle;
  const auto* source=graph_view(source_handle,err);if(!source)return false;
  if(!source_plan(*source,objects_[source_handle.slot].kind,options_,err))return false;
  workspace_snapshot inventory{};
  if(!list_objects(inventory,err)||!reserve(inventory,options_,false,report,err))return false;
  if(options_.cancellation.stop_requested()){
    report.cancelled=true;return fail(err,errc::unsupported,0,"edge-penalty analysis cancelled at a synchronous boundary");
  }
  memory_budget controller{options_.controller_bytes},query{options_.score_bytes};
  const bool completed=[&]() noexcept {
    minimum_mutation_plan plan{};buffer<record_edge_score> rows{query};
    auto preparation=graph_options(controller,*source,options_);
    report.attempted=true;
    if(!plan.initialize(*source,preparation,report.preparation,err,options_.cancellation)){
      report.cancelled=report.preparation.cancelled;return false;
    }
    const auto requested=graph_options(query,*source,options_);
    if(!plan.global_edge_penalties(rows,requested,report.analysis,err,options_.cancellation)){
      report.cancelled=report.analysis.cancelled;return false;
    }
    // Scientific completion precedes delivery; the consumer owns any accepted
    // copied prefix, while this private table still retires on every return.
    report.analyzed=true;
    return emit_rows(*source,rows,consumer,report,err);
  }();
  report.controller=budget_metrics(controller);report.score=budget_metrics(query);
  report.completed=completed;return completed;
}

bool workspace::penalty_graph(const char* destination,object_handle source_handle,object_handle& output,
    edge_penalty_consumer consumer,resident_edge_penalty_report& report,error& err) noexcept {
  report={};timer elapsed{report.total_ns};report.source=source_handle;
  uint32_t slot{};if(!graph_slot(destination,slot,err))return false;
  char copied_name[64]{};memcpy(copied_name,destination,strlen(destination)+1);
  const auto* source=graph_view(source_handle,err);if(!source)return false;
  if(!source_plan(*source,objects_[source_handle.slot].kind,options_,err))return false;
  if(!options_.output_bytes)return fail(err,errc::resource_limit,0,"edge-penalty projection needs a positive output limit");
  workspace_snapshot inventory{};
  if(!list_objects(inventory,err)||!reserve(inventory,options_,true,report,err))return false;
  if(options_.cancellation.stop_requested()){
    report.cancelled=true;return fail(err,errc::unsupported,0,"edge-penalty projection cancelled at a synchronous boundary");
  }
  memory_budget controller{options_.controller_bytes},query{options_.score_bytes};
  private_output staged{*memory_,report};report.output.limit_bytes=options_.output_bytes;
  const bool completed=[&]() noexcept {
    minimum_mutation_plan plan{};buffer<record_edge_score> rows{query};
    const auto preparation=graph_options(controller,*source,options_);
    report.attempted=true;
    if(!plan.initialize(*source,preparation,report.preparation,err,options_.cancellation)){
      report.cancelled=report.preparation.cancelled;return false;
    }
    if(!staged.create(options_.output_bytes,err))return false;
    const auto planned_output=graph_options(*staged.budget,*source,options_);
    const bool projected=plan.penalty_graph(*staged.value,planned_output,query,rows,
      report.projection,err,options_.cancellation);
    report.analysis=report.projection.analysis;report.analyzed=report.analysis.complete;
    report.cancelled=report.projection.cancelled;
    if(!projected)return false;
    if(options_.cancellation.stop_requested()){
      report.cancelled=true;return fail(err,errc::unsupported,0,"edge-penalty projection cancelled before publication");
    }
    auto& object=objects_[slot];memcpy(object.name,copied_name,strlen(copied_name)+1);
    object.value=staged.value;object.private_budget=staged.budget;
    object.kind=object_kind::loaded_dag;object.load_number=0;
    const object_handle published{slot,object.generation,this};staged.release();
    report.result=published;report.published=true;output=published;
    // Publication is atomic and complete. An external consumer failure cannot
    // roll back that owner, and reports retain the actual accepted row prefix.
    return emit_rows(*source,rows,consumer,report,err);
  }();
  staged.clear();
  report.controller=budget_metrics(controller);report.score=budget_metrics(query);
  report.completed=completed;return completed;
}
} // namespace ogi_phylo::larch3
