#include <ogi_phylo/larch3_workspace.hpp>

namespace ogi_phylo::larch3 {
bool workspace::rs_score(object_handle handle,rs_limits limits,resident_rs_score_report& report,error& err) noexcept {
  report={};report.source=handle;
  report.requested_work=limits.max_work;
  if(limits.max_work>options_.max_node_site_work)limits.max_work=options_.max_node_site_work;
  report.effective_work=limits.max_work;
  struct timer {uint64_t& out;uint64_t start{clock_ns()};~timer(){out=clock_ns()-start;}} elapsed{report.total_ns};
  const auto* source=graph_view(handle,err);if(!source)return false;
  if(objects_[handle.slot].kind!=object_kind::loaded_dag){
    report.preparation.status=rs_status::unsupported;
    return fail(err,errc::unsupported,0,"RS scoring requires directly loaded original raw observations");
  }
  workspace_snapshot inventory{};if(!list_objects(inventory,err))return false;
  if(!options_.score_bytes||!checked_add(inventory.reserved_bytes,options_.score_bytes,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS query reservation overflows");
  if(report.reserved_bytes>options_.aggregate_bytes)
    return fail(err,errc::resource_limit,0,"RS private query exceeds aggregate capacity");
  memory_budget query{options_.score_bytes};
  const bool completed=[&]() noexcept {
    report.attempted=true;
    if(options_.cancellation.stop_requested()){
      report.cancelled=true;report.preparation.status=rs_status::incomplete;
      return fail(err,errc::resource_limit,0,"RS query cancelled at a synchronous boundary");
    }
    rs_tree owner{};
    const load_options options{.memory=&query,.storage=options_.storage,.workers=1,
      .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    if(!owner.initialize(*source,options,limits,report.preparation,err))return false;
    if(options_.cancellation.stop_requested()){
      report.cancelled=true;report.scoring.status=rs_status::incomplete;
      return fail(err,errc::resource_limit,0,"RS query cancelled after observation preparation");
    }
    return owner.score(limits,report.scoring,err);
  }();
  report.score={query.limit(),query.current(),query.peak(),query.scratch_peak(),query.allocation_count(),query.tracked_copy_bytes()};
  report.completed=completed;return completed;
}
} // namespace ogi_phylo::larch3
