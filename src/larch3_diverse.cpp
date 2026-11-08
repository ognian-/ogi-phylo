#include <ogi_phylo/larch3_workspace.hpp>
#include "larch3_workspace_detail.hpp"
#include "staged_graph_output.hpp"

namespace ogi_phylo::larch3 {
namespace {
struct timer {
  uint64_t& elapsed;uint64_t start{clock_ns()};
  ~timer(){elapsed=clock_ns()-start;}
};
bool prefix_length(const char* name,size_t& length) noexcept {
  if(!name)return false;
  const auto letter=[](unsigned char c) noexcept {
    return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='_';
  };
  if(!letter(static_cast<unsigned char>(*name)))return false;
  size_t size{};
  for(;name[size];++size)
    if(size==61||(!letter(static_cast<unsigned char>(name[size]))&&!(name[size]>='0'&&name[size]<='9')))
      return false;
  length=size;return true;
}
resident_sample_budget budget_metrics(const memory_budget& memory) noexcept {
  return {memory.limit(),memory.current(),memory.peak(),memory.scratch_peak(),
    memory.allocation_count(),memory.tracked_copy_bytes()};
}
void observe_output(void* context,detail::staged_graph_observation phase,const memory_budget& budget) noexcept {
  if(phase!=detail::staged_graph_observation::before_cleanup)
    *static_cast<resident_sample_budget*>(context)=budget_metrics(budget);
}
struct ordered_outputs {
  detail::staged_graph_output slot[4];
  ordered_outputs(memory_budget& main,resident_diverse_sample_report& report) noexcept
    :slot{{main,{&report.jobs[0].output,observe_output}},
          {main,{&report.jobs[1].output,observe_output}},
          {main,{&report.jobs[2].output,observe_output}},
          {main,{&report.jobs[3].output,observe_output}}}{}
  // Preserve the old ascending slot cleanup; implicit reverse destruction then
  // finds empty managed stages and cannot observe any retired private budget.
  ~ordered_outputs(){for(auto& output:slot)output.clear();}
};
}

bool workspace::sample_diverse_trees(const char* prefix,object_handle source_handle,uint64_t seed,uint64_t start,
    uint64_t pool_size,size_t count,uint64_t keep_target,object_handle (&outputs)[4],
    resident_diverse_sample_report& report,error& err) noexcept {
  report={};timer elapsed{report.total_ns};
  report.source=source_handle;report.seed=seed;report.start=start;report.pool_size=pool_size;
  report.count=count;report.keep_target=keep_target;
  if(!count||count>4)return fail(err,errc::resource_limit,0,"resident diverse sampling needs 1..4 outputs");
  if(pool_size<count||(keep_target&&keep_target<count))
    return fail(err,errc::resource_limit,0,"diverse pool and explicit KEEP must cover the requested outputs");
  size_t length{};
  if(!prefix_length(prefix,length))return fail(err,errc::malformed,0,"invalid diverse sampling prefix (identifier, at most 61 bytes)");
  char copied_prefix[62]{};memcpy(copied_prefix,prefix,length+1);
  uint64_t last{};
  if(!checked_add(start,pool_size-1,last))return fail(err,errc::overflow,0,"diverse sampling logical ID range overflows");

  char names[4][64]{};uint32_t slots[4]{};bool reserved_slots[16]{};
  for(size_t i=0;i<count;++i){
    memcpy(names[i],copied_prefix,length);names[i][length]='_';names[i][length+1]=char('0'+i);
    uint32_t available{};if(!graph_slot(names[i],available,err)){err.offset=i;return false;}
    slots[i]=16;
    for(uint32_t j=0;j<16;++j)
      if(!objects_[j].occupied()&&!reserved_slots[j]&&detail::graph_generation_reusable(objects_[j].generation)){
        slots[i]=j;reserved_slots[j]=true;break;
      }
    if(slots[i]==16)return fail(err,errc::resource_limit,i,"insufficient free workspace graph slots for diverse sampling");
  }
  const auto* source=graph_view(source_handle,err);if(!source)return false;
  if(objects_[source_handle.slot].kind==object_kind::anchored_fragment)
    return fail(err,errc::unsupported,0,"anchored fragments cannot enter complete-graph diverse sampling");
  if(!source->finalized||source->root>=source->nodes.size()||source->nodes.size()>options_.max_nodes||
     source->edges.size()>options_.max_edges)
    return fail(err,errc::resource_limit,0,"diverse sampling source exceeds workspace graph bounds");
  if(!options_.workers||options_.workers>64||!options_.controller_bytes||!options_.working_bytes||
     !options_.score_bytes||!options_.output_bytes||!options_.tile_sites)
    return fail(err,errc::resource_limit,0,"invalid resident diverse worker/controller/graph plan");
  if((options_.genome_access!=fitch_genome_access::point&&options_.genome_access!=fitch_genome_access::stream&&
      options_.genome_access!=fitch_genome_access::stream_events&&options_.genome_access!=fitch_genome_access::stream_bulk)||
     (options_.emission!=fitch_emission::two_pass&&options_.emission!=fitch_emission::transition_journal))
    return fail(err,errc::invalid_graph,0,"invalid resident diverse Fitch policy");
  workspace_snapshot inventory{};if(!list_objects(inventory,err))return false;
  uint64_t private_limits{},reservation{};
  if(!checked_mul(count,options_.output_bytes,private_limits)||
     !checked_add(inventory.reserved_bytes,options_.controller_bytes,reservation)||
     !checked_add(reservation,options_.working_bytes,reservation)||
     !checked_add(reservation,options_.score_bytes,reservation)||!checked_add(reservation,private_limits,reservation))
    return fail(err,errc::overflow,0,"resident diverse aggregate reservation overflows");
  report.reserved_bytes=reservation;
  if(reservation>options_.aggregate_bytes)
    return fail(err,errc::resource_limit,0,"resident diverse private limits exceed aggregate capacity");
  const auto cancelled=[&]() noexcept {
    if(!options_.cancellation.stop_requested())return false;
    report.cancelled=true;
    return !fail(err,errc::unsupported,0,"resident diverse sampling cancelled; no outputs published");
  };
  if(cancelled())return false;

  memory_budget controller{options_.controller_bytes};ordered_outputs staged{*memory_,report};
  diverse_sampling_job jobs[4]{};
  for(size_t i=0;i<count;++i){
    report.jobs[i].output.limit_bytes=options_.output_bytes;
    if(!staged.slot[i].create(options_.output_bytes,err))return false;
    jobs[i].output=staged.slot[i].value();
    jobs[i].options={.memory=staged.slot[i].budget(),.storage=options_.storage,.workers=options_.workers,
      .max_nodes=options_.max_nodes,.max_edges=options_.max_edges,
      .root_boundary={&source->genome_storage,source->nodes[source->root].genome}};
  }
  diverse_sampling_options options{};options.memory=&controller;
  options.graphs={.memory=&controller,.storage=options_.storage,.workers=options_.workers,
    .max_nodes=options_.max_nodes,.max_edges=options_.max_edges,
    .root_boundary={&source->genome_storage,source->nodes[source->root].genome}};
  options.seed=seed;options.start=start;options.pool_size=pool_size;options.requested_trees=count;
  options.keep_target=keep_target;options.working_bytes=options_.working_bytes;options.score_bytes=options_.score_bytes;
  options.aggregate_owned_bytes=options_.aggregate_bytes;options.cancellation=options_.cancellation;
  options.algorithm={options_.tile_sites,options_.max_active_sites,options_.max_node_site_work};
  options.algorithm.genome_access=options_.genome_access;options.algorithm.emission=options_.emission;
  options.algorithm.max_journal_entries=options_.max_journal_entries;
  report.attempted=true;
  const bool completed=extract_diverse_trees(*source,options,jobs,count,report.extraction,err);
  for(size_t i=0;i<count;++i){
    auto& result=report.jobs[i];const auto& job=jobs[i];
    result.logical_id=job.logical_id;result.pool_index=job.pool_index;result.fitch_score=job.fitch_score;
    result.total_rf=job.total_rf;result.minimum_rf_to_selected=job.minimum_rf_to_selected;
    result.sum_rf_to_selected=job.sum_rf_to_selected;result.complete=job.complete;
    result.sampling=job.sampling;result.reassignment=job.reassignment;result.validation=job.validation;
  }
  report.cancelled=report.extraction.cancelled;
  if(!completed||cancelled())return false;
  const auto selected=report.extraction.selected;
  if(selected>count||report.extraction.completed_outputs!=selected)
    return fail(err,errc::invalid_graph,0,"diverse extraction completion count disagrees with selection");
  for(size_t i=0;i<selected;++i)
    if(!jobs[i].complete||!staged.slot[i].value()->finalized)
      return fail(err,errc::invalid_graph,i,"diverse extraction returned an incomplete selected owner");

  // All native work has drained. Publish only selected owners in one commit;
  // the remaining caller-planned private owners retire with the staging scope.
  object_handle committed[4]{};
  for(size_t i=0;i<selected;++i){
    auto& object=objects_[slots[i]];memcpy(object.name,names[i],length+3);
    object.value=staged.slot[i].value();object.private_budget=staged.slot[i].budget();
    object.kind=object_kind::fitch_tree;object.load_number=0;
    committed[i]={slots[i],object.generation,this};(void)staged.slot[i].detach();
  }
  report.published=selected;report.completed=true;
  for(size_t i=0;i<selected;++i)outputs[i]=committed[i];
  return true;
}
} // namespace ogi_phylo::larch3
