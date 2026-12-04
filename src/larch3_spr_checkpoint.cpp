#include <larch3/larch3_workspace.hpp>
#include "radius_spr_internal.hpp"
#include "staged_graph_output.hpp"
#include "larch3_workspace_detail.hpp"

#include <ogi/owned_object_array.hpp>

namespace matsen::larch3 {
namespace {
struct timer {
  uint64_t& elapsed;uint64_t start{clock_ns()};
  ~timer(){elapsed=clock_ns()-start;}
};
resident_sample_budget metrics(const memory_budget& memory) noexcept {
  return {memory.limit(),memory.current(),memory.peak(),memory.scratch_peak(),
    memory.allocation_count(),memory.tracked_copy_bytes()};
}
load_options graph_options(memory_budget* memory,const graph& source,const workspace_options& options) noexcept {
  return {.memory=memory,.storage=options.storage,.workers=options.workers,
    .max_nodes=options.max_search_nodes,.max_edges=options.max_edges,
    .root_boundary={&source.genome_storage,source.nodes[source.root].genome}};
}
struct lane_memory {
  memory_budget work,score;
  lane_memory(uint64_t working,uint64_t scoring) noexcept:work{working},score{scoring}{}
};
struct checkpoint_storage {
  memory_budget& memory;
  error& problem;
  static void* acquire(void* context,size_t bytes) noexcept {
    auto& storage=*static_cast<checkpoint_storage*>(context);
    return storage.memory.allocate(bytes,storage.problem,true);
  }
  static void release(void* context,void* data) noexcept {
    static_cast<checkpoint_storage*>(context)->memory.deallocate(data);
  }
  template<class T> bool allocate(ogi::owned_object_array<T>& objects,size_t count) noexcept {
    if(objects.try_allocate(count,{this,acquire,release}))return true;
    return problem.code!=errc::none?false:
      fail(problem,errc::resource_limit,count,"SPR checkpoint lane storage allocation failed");
  }
};
#if !defined(LARCH3_PUBLIC_RELEASE)
struct final_lanes {
  memory_budget& controller;resident_spr_checkpoint_report& report;
  memory_budget* extra{};size_t constructed{};
  fitch_generate_lane generation[64]{};
  fitch_verify_lane verification[64]{};
  static void sum(uint64_t& total,uint64_t value) noexcept {
    if(!checked_add(total,value,total))total=__UINT64_MAX__;
  }
  bool initialize(lane_memory* scan,uint32_t workers,size_t count,uint64_t limit,error& err) noexcept {
    const size_t additional=count>workers?count-workers:0;
    if(additional){
      extra=static_cast<memory_budget*>(controller.allocate(additional*sizeof(memory_budget),err));
      if(!extra)return false;
      for(;constructed<additional;++constructed)::new(static_cast<void*>(extra+constructed))memory_budget{limit};
    }
    for(size_t i=0;i<count;++i){
      auto* budget=i<workers?&scan[i].score:extra+i-workers;
      if(budget->current())return fail(err,errc::invalid_graph,i,"SPR checkpoint final SCORE root is not drained");
      generation[i].memory=budget;verification[i].memory=budget;
    }
    return true;
  }
  ~final_lanes(){
    for(size_t i=0;i<constructed;++i){
      const auto value=metrics(extra[i]);auto& total=report.extra_scoring;
      sum(total.limit_bytes,value.limit_bytes);sum(total.current_bytes,value.current_bytes);
      sum(total.peak_bytes,value.peak_bytes);sum(total.scratch_peak_bytes,value.scratch_peak_bytes);
      sum(total.allocations,value.allocations);sum(total.tracked_copy_bytes,value.tracked_copy_bytes);
      extra[i].~memory_budget();
    }
    controller.deallocate(extra);
  }
};
#endif
void observe_output(void* context,detail::staged_graph_observation phase,const memory_budget& budget) noexcept {
  if(phase!=detail::staged_graph_observation::before_cleanup)
    static_cast<resident_spr_checkpoint_report*>(context)->output=metrics(budget);
}
}

bool workspace::spr_checkpoint(const char* destination,object_handle source_handle,
    const spr_checkpoint_options& requested,object_handle& result,
    resident_spr_checkpoint_report& report,error& err) noexcept {
  auto operation=requested;
#if defined(LARCH3_PUBLIC_RELEASE)
  if (operation.optimizer.edit_mode != radius_spr_edit_mode::grammar)
    return fail(err,errc::unsupported,0,"adaptive optimizer requires grammar SPR");
#endif
  const bool process_grammar=options_.spr_optimizer.edit_mode==radius_spr_edit_mode::grammar;
  const bool grammar=process_grammar||operation.optimizer.edit_mode==radius_spr_edit_mode::grammar;
  const auto scoring=grammar?working_fitch_scoring::affected_ancestors:options_.radius_scoring;
  operation.source_removal_reuse&=options_.spr_source_removal_reuse;
  operation.direct_sparse_build&=options_.spr_direct_sparse_build;
  if(options_.spr_numeric_source_removal||grammar){
    if(!operation.numeric_source_removal){operation.numeric_source_records=options_.spr_numeric_source_records;
      operation.numeric_source_bytes=options_.spr_numeric_source_bytes;operation.numeric_source_work=options_.spr_numeric_source_work;}
    else{if(options_.spr_numeric_source_records<operation.numeric_source_records)operation.numeric_source_records=options_.spr_numeric_source_records;
      if(options_.spr_numeric_source_bytes<operation.numeric_source_bytes)operation.numeric_source_bytes=options_.spr_numeric_source_bytes;
      if(options_.spr_numeric_source_work<operation.numeric_source_work)operation.numeric_source_work=options_.spr_numeric_source_work;}
    operation.numeric_source_removal=true;
  }
  if(options_.spr_productive_optimizer||process_grammar){
    if(!operation.productive)operation.optimizer=options_.spr_optimizer;
    else{
      const auto narrow=[](uint64_t& value,uint64_t cap) noexcept {if(cap<value)value=cap;};
      narrow(operation.optimizer.max_passes,options_.spr_optimizer.max_passes);
      narrow(operation.optimizer.source_batch,options_.spr_optimizer.source_batch);
      narrow(operation.optimizer.max_source_visits,options_.spr_optimizer.max_source_visits);
      narrow(operation.optimizer.max_pairs,options_.spr_optimizer.max_pairs);
      narrow(operation.optimizer.max_publication_work,options_.spr_optimizer.max_publication_work);
      narrow(operation.optimizer.max_radius,options_.spr_optimizer.max_radius);
      narrow(operation.optimizer.neutral_pulses,options_.spr_optimizer.neutral_pulses);
      narrow(operation.optimizer.neutral_steps,options_.spr_optimizer.neutral_steps);
      narrow(operation.optimizer.neutral_pairs,options_.spr_optimizer.neutral_pairs);
      // A seed selects the declared policy; it is not a resource ceiling.
      // Typed productive requests retain their own seed. Authored requests
      // inherited the complete process options above.
      operation.optimizer.changed_neighborhood&=options_.spr_optimizer.changed_neighborhood;
      operation.optimizer.event_baseline&=options_.spr_optimizer.event_baseline;
      operation.optimizer.new_graft_tail&=options_.spr_optimizer.new_graft_tail;
      operation.optimizer.include_ancestors&=options_.spr_optimizer.include_ancestors;
      operation.optimizer.normalize_zero_edges&=options_.spr_optimizer.normalize_zero_edges;
      operation.optimizer.wide_regions&=options_.spr_optimizer.wide_regions;
      operation.optimizer.neutral_cohort_reuse&=options_.spr_optimizer.neutral_cohort_reuse;
    }
    operation.productive=true;
  }
  if(grammar){operation.productive=true;operation.optimizer.edit_mode=radius_spr_edit_mode::grammar;}
  if(operation.productive){operation.optimizer.radius=operation.radius;operation.optimizer.max_commits=operation.max_commits;
    operation.optimizer.max_scan_ns=operation.max_scan_ns;
    if(operation.pair_cap<operation.optimizer.max_pairs)operation.optimizer.max_pairs=operation.pair_cap;}
  report={};timer elapsed{report.total_ns};report.source=source_handle;report.operation=operation;
  uint32_t slot{};if(!graph_slot(destination,slot,err))return false;
  char name[64]{};detail::copy_name(name, destination);
  const auto* source=graph_view(source_handle,err);if(!source)return false;
  const auto kind=objects_[source_handle.slot].kind;
  if(kind!=object_kind::loaded_dag&&kind!=object_kind::sampled_tree&&
     kind!=object_kind::fitch_tree&&kind!=object_kind::imported_tree)
    return fail(err,errc::invalid_graph,0,"SPR checkpoint requires a complete eligible TREE");
  if(!source->finalized||!source->memory||source->root>=source->nodes.size())
    return fail(err,errc::invalid_graph,0,"SPR checkpoint source is not finalized");
  if(!operation.radius||!operation.pair_cap||!operation.packet_pairs||
     (!operation.productive&&!operation.max_completed_packets&&!operation.max_scan_ns))
    return fail(err,errc::invalid_graph,0,"SPR checkpoint needs positive radius/CAP/PACKET and a packet limit or soft budget");
  const auto region=options_.spr_region_root;
  if(region!=spr_no_id&&(!operation.productive||operation.optimizer.normalize_zero_edges))
    return fail(err,errc::unsupported,region,"regional SPR needs productive search with zero normalization disabled");
  if(!operation.max_commits)
    return fail(err,errc::invalid_graph,0,"SPR checkpoint max_commits must be positive");
  if(!operation.productive&&(operation.optimizer.neutral_pulses||operation.optimizer.max_radius||operation.optimizer.wide_regions))
    return fail(err,errc::invalid_graph,0,"SPR neutral pulses, radius growth and wide regions require the productive optimizer");
  if(!operation.productive&&operation.optimizer.neutral_cohort_reuse)
    return fail(err,errc::invalid_graph,0,"SPR neutral cohort reuse requires the productive optimizer");
  if(operation.max_commits>1&&scoring!=working_fitch_scoring::affected_ancestors)
    return fail(err,errc::invalid_graph,0,"multi-commit SPR checkpoint requires indexed scoring");
  if(operation.productive&&(scoring!=working_fitch_scoring::affected_ancestors||
      !operation.numeric_source_removal||operation.trial_scoring!=fitch_trial_scoring::sparse))
    return fail(err,errc::invalid_graph,0,"productive SPR requires indexed sparse numeric-source policy");
  uint64_t main_slots{};
  if(!checked_add(operation.max_commits,1,main_slots))
    return fail(err,errc::overflow,0,"SPR checkpoint commit plan overflows");
  if(operation.packet_pairs>__SIZE_MAX__/sizeof(radius_spr_candidate))
    return fail(err,errc::overflow,0,"SPR checkpoint packet span overflows");
  if(operation.support_cache_rows>fitch_support_cache_capacity)
    return fail(err,errc::invalid_graph,0,"SPR checkpoint ROWS must be 0..16");
  if(operation.trial_scoring!=fitch_trial_scoring::sparse&&operation.trial_scoring!=fitch_trial_scoring::dense_control)
    return fail(err,errc::invalid_graph,0,"SPR checkpoint trial scoring mode is invalid");
  if(!radius_spr_detail::numeric_policy({.trial_scoring=operation.trial_scoring,
      .source_removal_reuse=operation.source_removal_reuse,.numeric_source_removal=operation.numeric_source_removal,
      .numeric_source_records=operation.numeric_source_records,.numeric_source_bytes=operation.numeric_source_bytes,
      .numeric_source_work=operation.numeric_source_work},scoring,err,0))return false;
  if(operation.support_cache_rows&&scoring!=working_fitch_scoring::affected_ancestors)
    return fail(err,errc::invalid_graph,0,"SPR checkpoint positive ROWS requires index scoring");
  if(!options_.workers||options_.workers>spr_checkpoint_max_workers||!options_.controller_bytes||
     !options_.working_bytes||!options_.score_bytes||!options_.output_bytes||
     !options_.max_search_nodes||!options_.max_search_leaves||!options_.tile_sites||
     !options_.max_active_sites||!options_.max_node_site_work||
     (options_.storage!=storage_backend::chain&&options_.storage!=storage_backend::cdra)||
     (scoring!=working_fitch_scoring::full_tree&&scoring!=working_fitch_scoring::affected_ancestors))
    return fail(err,errc::resource_limit,0,"invalid SPR checkpoint worker/storage/scoring plan");
  if(!options_.fitch_generate_lanes||options_.fitch_generate_lanes>64||
     !options_.fitch_verify_lanes||options_.fitch_verify_lanes>64||
     (options_.fitch_generate_lanes>1&&options_.emission!=fitch_emission::transition_journal))
    return fail(err,errc::invalid_graph,0,"invalid SPR checkpoint final Fitch lane/emission plan");
  const auto final_count=operation.productive?uint64_t{1}:options_.fitch_generate_lanes>options_.fitch_verify_lanes
    ?options_.fitch_generate_lanes:options_.fitch_verify_lanes;
  report.extra_score_lanes=final_count>options_.workers?final_count-options_.workers:0;
  uint64_t leaves{};
  for(uint64_t i=0;i<source->nodes.size();++i)leaves+=source->nodes[i].kind==node_kind::leaf;
  if(source->nodes.size()>options_.max_search_nodes||source->edges.size()>options_.max_edges||
     leaves>options_.max_search_leaves)
    return fail(err,errc::resource_limit,0,"SPR checkpoint source exceeds search bounds");
  workspace_snapshot inventory{};if(!list_objects(inventory,err))return false;
  // Productive sources share the immutable MAIN and each own only SCORE.
  const auto lane_work=operation.productive?uint64_t{0}:options_.working_bytes;
  const auto first_lane_score=operation.productive&&options_.spr_optimizer_first_score_bytes
    ?options_.spr_optimizer_first_score_bytes:options_.score_bytes;
  uint64_t lane_work_limit{},other_score_limit{},extra_limit{},reservation{};
  if(!checked_mul(lane_work,options_.workers,lane_work_limit)||
     !checked_mul(options_.score_bytes,options_.workers-1,other_score_limit)||
     !checked_add(inventory.reserved_bytes,options_.controller_bytes,reservation)||
     !checked_add(reservation,lane_work_limit,reservation)||
     !checked_add(reservation,first_lane_score,reservation)||
     !checked_add(reservation,other_score_limit,reservation)||
     !checked_mul(report.extra_score_lanes,options_.score_bytes,extra_limit)||
     !checked_add(reservation,extra_limit,reservation)||
     !checked_add(reservation,options_.working_bytes,reservation)||
     !checked_add(reservation,options_.output_bytes,reservation))
    return fail(err,errc::overflow,0,"SPR checkpoint aggregate reservation overflows");
  report.reserved_bytes=reservation;
  if(reservation>options_.aggregate_bytes)
    return fail(err,errc::resource_limit,0,"SPR checkpoint private limits exceed aggregate capacity");
  if(options_.cancellation.stop_requested()){
    report.cancelled=true;return fail(err,errc::unsupported,0,"SPR checkpoint cancelled before scan");
  }
  memory_budget controller{options_.controller_bytes},main_memory{options_.working_bytes};
  checkpoint_storage storage{controller,err};
  ogi::owned_object_array<lane_memory> memories;
  detail::staged_graph_output staged{*memory_,{&report,observe_output}};report.output.limit_bytes=options_.output_bytes;
  const bool completed=[&]() noexcept {
    if(!storage.allocate(memories,options_.workers))return false;
    for(size_t i=0;i<options_.workers;++i)
      if(!memories.try_emplace_back(lane_work,i?options_.score_bytes:first_lane_score))
        return fail(err,errc::resource_limit,i,"SPR checkpoint cannot construct a lane budget");
    const auto publish=[&]() noexcept {
      auto& object=objects_[slot];detail::copy_name(object.name, name);
      object.value=staged.value();object.private_budget=staged.budget();object.kind=object_kind::fitch_tree;object.load_number=0;
      const object_handle published{slot,object.generation,this};(void)staged.detach();
      report.result=published;report.published=true;result=published;return true;
    };
#if !defined(LARCH3_PUBLIC_RELEASE)
    ogi::owned_object_array<working_tree> workers;
    radius_spr_parallel_lane lanes[spr_checkpoint_max_workers]{};
    if(!operation.productive){
      if(!storage.allocate(workers,options_.workers))return false;
      for(size_t i=0;i<options_.workers;++i){
        const auto tree=workers.try_emplace_back();
        if(!tree)return fail(err,errc::resource_limit,i,"SPR checkpoint cannot construct a working tree");
        lanes[i]={.working=*tree,.working_memory=&memories[i].work,.memory=&memories[i].score};
      }
    }
#endif
    sampling_executor executor{};
    const auto capacity=final_count>options_.workers?final_count:options_.workers;
    if(!executor.initialize(size_t(capacity),{.memory=&controller,.workers=options_.workers,
         .aggregate_owned_bytes=options_.aggregate_bytes,.cancellation=options_.cancellation},err))return false;
    buffer<radius_spr_candidate> candidates{controller};
    if(!operation.productive&&!candidates.resize(size_t(operation.packet_pairs),err))return false;
    radius_spr_rank rank{};radius_spr_ranked_packet_job packet{};auto& job=packet.scan;
    job.source=source;job.options=graph_options(nullptr,*source,options_);
    job.algorithm={.tile_sites=options_.tile_sites,.max_active_sites=options_.max_active_sites,
      .max_node_site_work=options_.max_node_site_work,.genome_access=options_.genome_access,
      .emission=options_.emission,.max_journal_entries=options_.max_journal_entries,
      .support_cache_rows=operation.support_cache_rows,.trial_scoring=operation.trial_scoring,
      .source_removal_reuse=operation.source_removal_reuse&&options_.spr_source_removal_reuse,
      .direct_sparse_build=operation.direct_sparse_build&&options_.spr_direct_sparse_build,
      .numeric_source_removal=operation.numeric_source_removal,.numeric_source_records=operation.numeric_source_records,
      .numeric_source_bytes=operation.numeric_source_bytes,.numeric_source_work=operation.numeric_source_work};
    job.operation={operation.radius,operation.pair_cap,scoring};job.max_moves=1;
    job.lane_count=options_.workers;job.candidates=candidates.data();
    job.candidate_capacity=candidates.size();job.ranks=&rank;job.rank_capacity=1;
    job.leaf_access=working_fitch_leaf_access::stream;job.trial_history=spr_trial_history::reuse_scratch;
    report.attempted=true;
    working_tree main{};
#if !defined(LARCH3_PUBLIC_RELEASE)
    if(operation.productive)
#endif
    {
      if(!main.initialize(*source,graph_options(&main_memory,*source,options_),err,{main_slots})||
         !staged.create(options_.output_bytes,err))return false;
      radius_spr_optimizer_lane source_lanes[spr_checkpoint_max_workers]{};
      for(uint32_t i=0;i<options_.workers;++i)source_lanes[i].memory=&memories[i].score;
      radius_spr_optimizer_job productive{};productive.working=&main;productive.algorithm=job.algorithm;
      productive.operation=operation.optimizer;productive.lanes=source_lanes;productive.lane_count=options_.workers;
      productive.output=staged.value();productive.output_options=graph_options(staged.budget(),*source,options_);
      if(region!=spr_no_id){productive.region_source=source;productive.region_root=region;}
      productive.accepted=options_.spr_optimizer_accepted;
      productive.accepted_context=options_.spr_optimizer_accepted_context;
      const bool optimized=executor.run_radius_spr_optimizer(productive,err);
      report.optimizer=productive.report;report.assignment=productive.report.assignment;report.verification=productive.report.verification;
      report.baseline_score=productive.report.initial_score;report.baseline_ua_score=productive.report.initial_ua_score;
      report.score=productive.report.score;report.ua_score=productive.report.ua_score;report.move=productive.report.last_move;
      report.scanned=productive.report.score_known;report.cancelled=productive.report.cancelled;
      if(!optimized){if(productive.problem.code!=errc::none)err=productive.problem;return false;}
      if(!productive.report.published||!staged.value()->finalized||
         report.assignment.score!=report.score||report.assignment.ua_score!=report.ua_score||
         report.verification.score!=report.score||report.verification.ua_score!=report.ua_score)
        return fail(err,errc::invalid_graph,0,"productive SPR owned publication differs from current endpoint");
      report.verified=true;report.improved=productive.report.improved;
      if(options_.cancellation.stop_requested()){
        report.cancelled=true;return fail(err,errc::unsupported,0,"SPR checkpoint cancelled before publication");
      }
      return publish();
    }
#if !defined(LARCH3_PUBLIC_RELEASE)
    job.lanes=lanes;
    sampling_spr_batch_metrics batch{};
    bool scanned{};
    if(operation.max_commits>1){
      if(!main.initialize(*source,graph_options(&main_memory,*source,options_),err,{main_slots}))return false;
      job.logical_work=&main;
      scanned=executor.run_radius_spr_retained_prefix(main,packet,
        {operation.max_commits,operation.max_completed_packets,operation.max_scan_ns},report.retained,err);
    }else scanned=executor.run_radius_spr_ranked_prefix(packet,operation.max_completed_packets,batch,err,operation.max_scan_ns);
    report.scan=job.report;report.packets=packet.packets;report.checkpoint=packet.checkpoint;
    report.cancelled=packet.checkpoint.cancelled||job.report.scan.cancelled||report.retained.cancelled;
    uint64_t copy_cells{};
    if(!checked_add(job.report.scan.index.support_cache_build_cells,job.report.scan.index.support_cache_query_cells,copy_cells)||
       !checked_mul(copy_cells,4*sizeof(uint64_t),report.support_cache_copy_bytes))
      report.support_cache_copy_bytes=__UINT64_MAX__;
    if(operation.max_commits>1)report.support_cache_copy_bytes=report.retained.support_cache_copy_bytes;
    report.baseline_score=operation.max_commits>1?report.retained.initial_score:packet.checkpoint.baseline_score;
    report.baseline_ua_score=operation.max_commits>1?report.retained.initial_ua_score:packet.checkpoint.baseline_ua_score;
    report.score=operation.max_commits>1?report.retained.score:report.baseline_score;
    report.ua_score=operation.max_commits>1?report.retained.ua_score:report.baseline_ua_score;
    if(!scanned)return false;
    report.scanned=operation.max_commits==1||report.retained.attempted_scans!=0;
    if(operation.max_commits>1?!report.retained.committed_moves:!packet.checkpoint.available)return true;
    if(options_.cancellation.stop_requested()){
      report.cancelled=true;return fail(err,errc::unsupported,0,"SPR checkpoint cancelled before replay");
    }
    const auto best=packet.checkpoint.best;
    if(operation.max_commits>1)report.move=report.retained.last_move;
    else{
      if(!main.initialize(*source,graph_options(&main_memory,*source,options_),err,{1}))return false;
      radius_spr_detail::replay_result replay{};
      const bool replayed=radius_spr_detail::replay(main,best.src,best.dst,0,replay,err,options_.cancellation);
      report.move=replay.move;report.cancelled|=replay.cancelled;
      if(!replayed)return false;
      if(!replay.committed)return fail(err,errc::invalid_graph,0,"SPR checkpoint replay did not commit privately");
    }
    if(!staged.create(options_.output_bytes,err))return false;
    graph projection{};working_fitch_job fit{};fit.input=&main;fit.memory=staged.budget();
    fit.options=graph_options(staged.budget(),*source,options_);fit.algorithm=job.algorithm;
    fit.mode=working_fitch_mode::compact_snapshot;fit.projection=&projection;fit.output=staged.value();
    bool verified{};
    if(final_count>1){
      final_lanes final{controller,report};
      if(!final.initialize(memories.data(),options_.workers,size_t(final_count),options_.score_bytes,err))return false;
      sampling_spr_batch_metrics assignment{};
      verified=options_.fitch_generate_lanes>1
        ?executor.run_working_fitch(&fit,1,final.generation,size_t(options_.fitch_generate_lanes),
          final.verification,size_t(options_.fitch_verify_lanes),assignment,err)
        :executor.run_working_fitch(&fit,1,final.verification,size_t(options_.fitch_verify_lanes),assignment,err);
    }else verified=run_working_fitch(fit);
    report.projection=fit.compact;report.assignment=fit.reassignment;report.verification=fit.validation;
    report.parallel_generation=fit.parallel_generation;report.parallel_verification=fit.parallel_verification;
    report.cancelled|=fit.status==sampling_job_status::cancelled||
      fit.parallel_generation.cancelled||fit.parallel_verification.cancelled||options_.cancellation.stop_requested();
    if(!verified){
      if(fit.problem.code!=errc::none)err=fit.problem;
      else if(err.code==errc::none)fail(err,errc::invalid_graph,0,"SPR checkpoint final Fitch query rejected");
      return false;
    }
    const auto expected_score=operation.max_commits>1?report.retained.score:best.score;
    const auto expected_ua=operation.max_commits>1?report.retained.ua_score:best.ua_score;
    if(fit.score!=expected_score||fit.ua_score!=expected_ua||fit.score>=report.baseline_score)
      return fail(err,errc::invalid_graph,0,"SPR checkpoint independent score disagrees with strict witness");
    report.verified=true;report.improved=true;report.score=fit.score;report.ua_score=fit.ua_score;
    if(options_.cancellation.stop_requested()){
      report.cancelled=true;return fail(err,errc::unsupported,0,"SPR checkpoint cancelled before publication");
    }
    return publish();
#endif
  }();
  staged.clear();report.main_working=metrics(main_memory);
  report.worker_count=uint32_t(memories.size());
  for(size_t i=0;i<memories.size();++i){
    report.lane_working[i]=metrics(memories[i].work);report.lane_scoring[i]=metrics(memories[i].score);
  }
  memories.reset();report.controller=metrics(controller);
  if(completed&&report.published&&options_.spr_publications.published){
    const spr_whole_publication publication{objects_[report.result.slot].value,report.source,report.result,report.score,report.ua_score};
    options_.spr_publications.published(options_.spr_publications.user,publication);
  }
  return completed;
}
} // namespace matsen::larch3
