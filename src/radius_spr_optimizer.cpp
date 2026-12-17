#include <ogi/magic/cstddef.hpp>
#include "radius_spr_optimizer_internal.hpp"
#include "working_fitch_search_internal.hpp"
#include "spr_publication.hpp"
#include "ordinary_zero_traceback_internal.hpp"
#include "radius_spr_internal.hpp"
#include <larch3/sampling_spr.hpp>
#include <ogi/sort.hpp>

namespace matsen::radius_spr_optimizer_detail {
namespace {
bool add(uint64_t& out,uint64_t value,error& err) noexcept {
  return checked_add(out,value,out)||fail(err,errc::overflow,value,"productive SPR accounting overflows");
}
template<class T> bool put(buffer<T>& out,const T& value,memory_budget& memory,error& err) noexcept {
  if(!out.push(value,err))return false;
  memory.note_copy(sizeof(T));return true;
}
bool merge(working_fitch_index_metrics& out,const working_fitch_index_metrics& in,error& err) noexcept {
  uint64_t* targets[]{&out.query_attempts,&out.queries,&out.affected_nodes,&out.node_site_cells,&out.edge_site_cells,
    &out.scratch_allocations,&out.scratch_initialized_entries,&out.scratch_reset_entries,
    &out.support_cache_query_cells,&out.support_cache_delta_cells,&out.query_ns};
  const uint64_t values[]{in.query_attempts,in.queries,in.affected_nodes,in.node_site_cells,in.edge_site_cells,
    in.scratch_allocations,in.scratch_initialized_entries,in.scratch_reset_entries,
    in.support_cache_query_cells,in.support_cache_delta_cells,in.query_ns};
  for(size_t i=0;i<sizeof(values)/sizeof(*values);++i)if(!add(*targets[i],values[i],err))return false;
  if(in.query_workspace_bytes>out.query_workspace_bytes)out.query_workspace_bytes=in.query_workspace_bytes;
  if(in.workspace_bytes>out.workspace_bytes)out.workspace_bytes=in.workspace_bytes;
  return working_fitch_detail::accumulate_sparse_metrics(out,in,err);
}
bool merge(working_fitch_index_promotion_metrics& out,const working_fitch_index_promotion_metrics& in,error& err) noexcept {
  if(!merge(out.work,in.work,err))return false;
  uint64_t* targets[]{&out.mask_write_bytes,&out.parent_writes,&out.appended_rows,&out.reused_rows,
    &out.support_cache_old_mask_bytes,&out.support_cache_write_cells,&out.support_cache_evicted_rows,
    &out.sparse_rows_replaced,&out.sparse_records_written};
  const uint64_t values[]{in.mask_write_bytes,in.parent_writes,in.appended_rows,in.reused_rows,
    in.support_cache_old_mask_bytes,in.support_cache_write_cells,in.support_cache_evicted_rows,
    in.sparse_rows_replaced,in.sparse_records_written};
  for(size_t i=0;i<sizeof(values)/sizeof(*values);++i)if(!add(*targets[i],values[i],err))return false;
  return true;
}
bool merge_preparation(working_fitch_index_metrics& out,const working_fitch_index_metrics& in,error& err) noexcept {
  if(!merge(out,in,err))return false;
  uint64_t* targets[]{&out.baseline_node_site_cells,&out.baseline_edge_site_cells,&out.prepare_ns,
    &out.baseline_topology_ns,&out.baseline_discovery_ns,&out.baseline_dp_lane_ns,
    &out.support_cache_build_cells,&out.sparse_capture_cells,&out.sparse_capture_ns};
  const uint64_t values[]{in.baseline_node_site_cells,in.baseline_edge_site_cells,in.prepare_ns,
    in.baseline_topology_ns,in.baseline_discovery_ns,in.baseline_dp_lane_ns,
    in.support_cache_build_cells,in.sparse_capture_cells,in.sparse_capture_ns};
  for(size_t i=0;i<sizeof(values)/sizeof(*values);++i)if(!add(*targets[i],values[i],err))return false;
  uint64_t* maxima[]{&out.active_nodes,&out.active_sites,&out.mask_cells,&out.mask_bytes,&out.support_cache_rows,&out.support_cache_bytes};
  const uint64_t dimensions[]{in.active_nodes,in.active_sites,in.mask_cells,in.mask_bytes,in.support_cache_rows,in.support_cache_bytes};
  for(size_t i=0;i<sizeof(dimensions)/sizeof(*dimensions);++i)if(dimensions[i]>*maxima[i])*maxima[i]=dimensions[i];
  out.prepared|=in.prepared;return true;
}
struct normalization_observation {
  radius_spr_optimizer_report& out;memory_budget& controller;memory_budget& score;
  uint64_t began{clock_ns()},controller_copies{controller.tracked_copy_bytes()},score_copies{score.tracked_copy_bytes()};
  ~normalization_observation(){
    uint64_t copies{},total{};
    if(!checked_add(controller.tracked_copy_bytes()-controller_copies,score.tracked_copy_bytes()-score_copies,copies)||
       !checked_add(out.normalization_copy_bytes,copies,total))out.normalization_copy_bytes=__UINT64_MAX__;
    else out.normalization_copy_bytes=total;
    if(!checked_add(out.normalization_ns,clock_ns()-began,total))out.normalization_ns=__UINT64_MAX__;
    else out.normalization_ns=total;
  }
};
bool overlap(const void* a,uint64_t n,const void* b,uint64_t m) noexcept {
  if(!n||!m)return false;
  const auto x=reinterpret_cast<uintptr_t>(a),y=reinterpret_cast<uintptr_t>(b);
  return x<=y?y-x<n:x-y<m;
}
bool initial_basis(const radius_spr_optimizer_job& job,uint64_t lane_bytes,
    ogi::stop_token stop,bool& cancelled,error& err) noexcept {
  const auto& options=job.operation;
  const bool regional=job.region_root!=spr_no_id;
  if(!job.initial_priority_count&&!regional)return true;
  if(job.initial_priority_count&&(job.initial_priority_count>64||!job.priority_source||!job.initial_priority_sources||
     reinterpret_cast<uintptr_t>(job.initial_priority_sources)%alignof(uint64_t)))
    return fail(err,errc::invalid_graph,0,"productive SPR initial priority needs an aligned bounded source list");
  const auto bytes=uint64_t(job.initial_priority_count)*sizeof(uint64_t);
  if(bytes>__UINTPTR_MAX__-reinterpret_cast<uintptr_t>(job.initial_priority_sources))
    return fail(err,errc::invalid_graph,0,"productive SPR initial priority span overflows");
  if(overlap(job.initial_priority_sources,bytes,&job,sizeof(job))||
     overlap(job.initial_priority_sources,bytes,job.working,sizeof(working_tree))||
     overlap(job.initial_priority_sources,bytes,job.output,sizeof(graph))||
     overlap(job.initial_priority_sources,bytes,job.lanes,lane_bytes))
    return fail(err,errc::invalid_graph,0,"productive SPR initial priority overlaps mutable descriptors");
  const auto& main=*job.working;const auto* source=main.source();
  if(options.normalize_zero_edges||main.anchor_provenance()||(job.initial_priority_count&&job.priority_source!=source)||
     (regional&&job.region_source!=source)||
     source->root>=source->nodes.size()||main.root()!=source->root||
     main.node_slots()!=source->nodes.size()||main.edge_slots()!=source->edges.size()||
     main.live_node_count()!=source->nodes.size()||main.live_edge_count()!=source->edges.size())
    return fail(err,errc::invalid_graph,0,"productive SPR frozen guidance needs the unnormalized complete source basis");
  if(regional&&(job.region_root>=main.node_slots()||job.region_root==main.root()||job.region_root==main.tree_root()||
      !main.node_at(job.region_root).active||main.node_at(job.region_root).kind!=node_kind::inner))
    return fail(err,errc::invalid_graph,job.region_root,"productive SPR inside region needs a proper active inner carrier");
  const auto boundary=main.boundary();const auto& ua=source->nodes[source->root];
  if(ua.kind!=node_kind::ua||ua.outgoing_count!=1||boundary.storage!=&source->genome_storage||
     boundary.genome.id!=ua.genome.id||boundary.genome.count!=ua.genome.count)
    return fail(err,errc::invalid_graph,0,"productive SPR frozen guidance source boundary differs");
  for(uint64_t id=0;id<main.node_slots();++id){
    if(stop.stop_requested()){cancelled=true;return fail(err,errc::unsupported,id,"productive SPR frozen basis validation cancelled");}
    const auto& actual=main.node_at(id);const auto& expected=source->nodes[id];
    if(!actual.active||actual.source_node!=id||actual.kind!=expected.kind||
       actual.genome.id!=expected.genome.id||actual.genome.count!=expected.genome.count||
       actual.child_count!=expected.outgoing_count||expected.outgoing_begin>source->outgoing.size()||
       expected.outgoing_count>source->outgoing.size()-expected.outgoing_begin||
       expected.incoming_begin>source->incoming.size()||expected.incoming_count>source->incoming.size()-expected.incoming_begin)
      return fail(err,errc::invalid_graph,id,"productive SPR frozen basis node provenance differs");
    if(id==source->root){
      if(expected.incoming_count||actual.parent_edge!=spr_no_id)
        return fail(err,errc::invalid_graph,id,"productive SPR frozen basis UA parent differs");
    }else if(expected.incoming_count!=1||actual.parent_edge!=source->incoming[expected.incoming_begin])
      return fail(err,errc::invalid_graph,id,"productive SPR frozen basis source parent differs");
    const auto first=expected.outgoing_count?source->outgoing[expected.outgoing_begin]:spr_no_id;
    const auto last=expected.outgoing_count?source->outgoing[expected.outgoing_begin+expected.outgoing_count-1]:spr_no_id;
    if(actual.first_child!=first||actual.last_child!=last)
      return fail(err,errc::invalid_graph,id,"productive SPR frozen basis source adjacency differs");
    for(uint64_t at=0;at<expected.outgoing_count;++at){
      if(stop.stop_requested()){cancelled=true;return fail(err,errc::unsupported,id,"productive SPR frozen basis validation cancelled");}
      const auto edge=source->outgoing[expected.outgoing_begin+at];
      const auto previous=at?source->outgoing[expected.outgoing_begin+at-1]:spr_no_id;
      const auto next=at+1<expected.outgoing_count?source->outgoing[expected.outgoing_begin+at+1]:spr_no_id;
      if(edge>=main.edge_slots()||main.edge_at(edge).previous!=previous||main.edge_at(edge).next!=next)
        return fail(err,errc::invalid_graph,id,"productive SPR frozen basis source child order differs");
    }
  }
  for(uint64_t id=0;id<main.edge_slots();++id){
    if(stop.stop_requested()){cancelled=true;return fail(err,errc::unsupported,id,"productive SPR frozen basis validation cancelled");}
    const auto& actual=main.edge_at(id);const auto& expected=source->edges[id];
    if(!actual.active||actual.parent!=expected.parent||actual.child!=expected.child||
       ogi::magic::memcmp(&actual.weight,&expected.weight,sizeof(float)))
      return fail(err,errc::invalid_graph,id,"productive SPR frozen basis edge differs");
  }
  for(size_t at=0;at<job.initial_priority_count;++at){
    const auto id=job.initial_priority_sources[at];
    if(id>=main.node_slots()||id==main.root()||id==main.tree_root()||!main.node_at(id).active)
      return fail(err,errc::invalid_graph,at,"productive SPR initial priority source is not current and proper");
    for(size_t previous=0;previous<at;++previous)if(job.initial_priority_sources[previous]==id)
      return fail(err,errc::invalid_graph,at,"productive SPR initial priority source is repeated");
    if(regional){
      auto ancestor=id;uint64_t depth{};
      while(ancestor!=job.region_root&&ancestor!=main.root()){
        if(stop.stop_requested()){cancelled=true;return fail(err,errc::unsupported,at,"productive SPR regional priority validation cancelled");}
        if(++depth>main.live_node_count())return fail(err,errc::invalid_graph,id,"productive SPR regional priority ancestry cycles");
        const auto edge=main.node_at(ancestor).parent_edge;
        if(edge>=main.edge_slots())return fail(err,errc::invalid_graph,id,"productive SPR regional priority parent is absent");
        ancestor=main.edge_at(edge).parent;
      }
      if(id==job.region_root||ancestor!=job.region_root)
        return fail(err,errc::invalid_graph,at,"productive SPR initial priority is outside its inside region");
    }
  }
  return true;
}
bool preflight(radius_spr_optimizer_job& job,memory_budget& controller,uint64_t aggregate,size_t capacity,
    uint64_t& reservation,ogi::stop_token stop,bool& cancelled,error& err) noexcept {
  err={};cancelled=false;
  const auto& options=job.operation;
  if(options.edit_mode!=radius_spr_edit_mode::splice&&options.edit_mode!=radius_spr_edit_mode::grammar)
    return fail(err,errc::invalid_graph,0,"invalid productive SPR edit mode");
  const auto finite=[](uint64_t n) noexcept{return n&&n!=__UINT64_MAX__;};
  if(!job.working||!job.output||!job.output_options.memory||!job.lanes||!job.lane_count||
     job.lane_count>capacity||job.lane_count>64||job.status!=sampling_job_status::pending||
     !finite(options.radius)||!finite(options.max_passes)||!finite(options.max_commits)||
     !finite(options.source_batch)||!finite(options.max_source_visits)||!finite(options.max_pairs)||
     !finite(options.max_publication_work)||(options.neutral_pulses&&
      (!finite(options.neutral_pulses)||!finite(options.neutral_steps)||!finite(options.neutral_pairs)))||
     (options.max_radius&&(!finite(options.max_radius)||options.max_radius<options.radius))||
     (options.event_baseline&&!job.algorithm.direct_sparse_build)||!job.algorithm.numeric_source_removal||
     !radius_spr_detail::numeric_policy(job.algorithm,working_fitch_scoring::affected_ancestors,err,0))
    return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"productive SPR needs finite limits and indexed numeric source lanes");
  if(reinterpret_cast<uintptr_t>(job.working)%alignof(working_tree)||
     reinterpret_cast<uintptr_t>(job.output)%alignof(graph)||
     reinterpret_cast<uintptr_t>(job.lanes)%alignof(radius_spr_optimizer_lane))
    return fail(err,errc::invalid_graph,0,"productive SPR descriptors are misaligned");
  uint64_t span{};if(!checked_mul(job.lane_count,sizeof(radius_spr_optimizer_lane),span)||span>__SIZE_MAX__)
    return fail(err,errc::overflow,0,"productive SPR lane span overflows");
  if(overlap(job.working,sizeof(working_tree),job.output,sizeof(graph))||
     overlap(&job,sizeof(job),job.working,sizeof(working_tree))||
     overlap(&job,sizeof(job),job.output,sizeof(graph))||overlap(job.lanes,span,&job,sizeof(job)))
    return fail(err,errc::invalid_graph,0,"productive SPR records overlap owners");
  if(!job.working->usable()||job.working->trial_pending()||!job.working->source()||
     !job.working->source()->finalized||!job.working->source()->memory||!job.working->memory())
    return fail(err,errc::invalid_graph,0,"productive SPR needs a restored private MAIN");
  if(options.normalize_zero_edges&&job.working->anchor_provenance())
    return fail(err,errc::unsupported,0,"zero normalization is an unconstrained ordinary-tree policy");
  const auto* source=job.working->source();auto* main=job.working->memory();auto* output=job.output_options.memory;
  if(main==source->memory||main==&controller||output==main||output==source->memory||output==&controller||
     job.output==source||job.output->memory||job.output->finalized||job.output->nodes.size()||job.output->edges.size())
    return fail(err,errc::invalid_graph,0,"productive SPR requires fresh output and disjoint SOURCE/MAIN/output/controller");
  if(!initial_basis(job,span,stop,cancelled,err))return false;
  reservation=controller.limit();
  if(!add(reservation,source->memory->current(),err)||!add(reservation,main->limit(),err)||!add(reservation,output->limit(),err))return false;
  for(size_t i=0;i<job.lane_count;++i){auto* memory=job.lanes[i].memory;
    if(!memory||reinterpret_cast<uintptr_t>(memory)%alignof(memory_budget)||memory==main||
       memory==source->memory||memory==output||memory==&controller)
      return fail(err,errc::invalid_graph,i,"productive SPR lanes need private SCORE budgets");
    for(size_t j=0;j<i;++j)if(job.lanes[j].memory==memory)
      return fail(err,errc::invalid_graph,i,"productive SPR lanes share SCORE");
    if(!add(reservation,memory->limit(),err))return false;
  }
  return reservation<=aggregate||fail(err,errc::resource_limit,0,"productive SPR private reservations exceed aggregate");
}
struct ancestor_mark {uint64_t generation{},depth{};};
struct visit {uint64_t id{},depth{};};
struct cohort_parent {uint64_t id{},child_degrees{};};
uint64_t neutral_mix(uint64_t value) noexcept {
  value=(value^(value>>30))*0xbf58476d1ce4e5b9ULL;
  value=(value^(value>>27))*0x94d049bb133111ebULL;
  return value^(value>>31);
}
}
bool access::dispatch(sampling_executor& executor,source_job* jobs,size_t count,
    sampling_spr_batch_metrics& report,error& err) noexcept {
  return executor.run_optimizer_sources(jobs,count,report,err);
}
bool run_source_job(source_job& job,ogi::stop_token stop) noexcept {
  job.okay=false;
  for(uint64_t i=job.begin;i<job.end;++i){
    if(stop.stop_requested()){job.cancelled=true;return fail(job.problem,errc::unsupported,i,"productive SPR source range cancelled");}
    // Check before beginning the next whole source, not only after the range.
    // This is a normal paid prefix, distinct from pair exhaustion/cancellation.
    if(job.max_scan_ns&&clock_ns()-job.scan_started_ns>=job.max_scan_ns){
      job.time_limited=job.okay=true;return true;
    }
    working_fitch_detail::source_search_result result{};
    ++job.visited;
    const auto remaining=job.pairs<=job.max_pairs?job.max_pairs-job.pairs:0;
    const bool okay=job.query->search_source(*job.working,job.sources[size_t(i)],job.algorithm,
      {.radius=job.radius,.max_pairs=remaining,.strict_upper=job.strict_upper,.include_ancestors=job.include_ancestors,.allow_equal=job.allow_equal,
       .selection_seed=job.selection_seed,.inside_root=job.inside_root},job.metrics,result,job.problem,stop);
    if(!add(job.pairs,result.pairs_considered,job.problem)||!add(job.exact,result.pairs_exact,job.problem)||
       !add(job.cutoffs,result.pairs_pruned,job.problem)||!add(job.invalid,result.pairs_invalid,job.problem)||
       !add(job.regions_pruned,result.regions_pruned,job.problem)||
       !add(job.pairs_region_skipped,result.pairs_region_skipped,job.problem))return false;
    job.pruned+=result.source_pruned;job.cancelled|=result.cancelled;
    auto& out=job.candidates[size_t(i)];out={result.src,result.dst,result.lca,result.total,job.epoch,result.found,result.completed};
    if(!okay)return false;
    if(result.limit_reached){job.limited=true;job.okay=true;return true;}
  }
  job.completed=job.okay=true;return true;
}
bool run(sampling_executor& executor,memory_budget& controller,uint64_t aggregate,size_t capacity,
    ogi::stop_token stop,radius_spr_optimizer_job& job,error& err) noexcept {
  const auto priority_started=(job.initial_priority_count||job.region_root!=spr_no_id)?clock_ns():0;
  uint64_t reservation{};bool preflight_cancelled{};
  if(!preflight(job,controller,aggregate,capacity,reservation,stop,preflight_cancelled,err)){
    if(preflight_cancelled&&job.status==sampling_job_status::pending){
      // Explicit validation cancellation precedes optimizer admission. Keep
      // its receipt without claiming an attempt, score or publication.
      job.report={};job.problem=err;job.status=sampling_job_status::cancelled;
      job.report.cancelled=true;job.report.stop=radius_spr_optimizer_stop::cancelled;job.report.stop_error=err;
    }
    return false;
  }
  const auto priority_preflight_ns=priority_started?clock_ns()-priority_started:0;
  job.report={};job.problem={};job.status=sampling_job_status::running;auto& report=job.report;
  report.attempted=true;report.reserved_bytes=reservation;const auto started=priority_started?priority_started:clock_ns();
  struct elapsed {radius_spr_optimizer_report& r;uint64_t began;~elapsed(){r.total_ns=clock_ns()-began;}} total{report,started};
  auto& main=*job.working;auto options=job.operation;
  const bool grammar=options.edit_mode==radius_spr_edit_mode::grammar;
  report.effective_radius=options.radius;
  const auto failure=[&]() noexcept {job.problem=err;job.status=stop.stop_requested()?sampling_job_status::cancelled:sampling_job_status::failed;
    report.cancelled=stop.stop_requested();report.stop=report.cancelled?radius_spr_optimizer_stop::cancelled:
      err.code==errc::resource_limit?radius_spr_optimizer_stop::resource_limit:radius_spr_optimizer_stop::invalid;
    report.stop_error=err;return false;};
  auto before=clock_ns();if(!spr_publication_detail::admit_source(*main.source(),err,stop))return failure();
  const bool regional=job.region_root!=spr_no_id;
  uint64_t inside_root=job.region_root,outside_parent=spr_no_id;
  buffer<uint8_t> region_members{controller,true};
  buffer<uint64_t> region_ids{controller,true};
  if(regional){
    report.regional=true;report.initial_region_root=report.region_root=inside_root;
    outside_parent=main.edge_at(main.node_at(inside_root).parent_edge).parent;
    if(!region_members.resize(size_t(main.node_slots()),err))return failure();
    buffer<uint64_t> pending{controller,true};
    region_members[size_t(inside_root)]=1;controller.note_copy(sizeof(uint8_t));
    if(!put(pending,inside_root,controller,err))return failure();
    for(size_t at=0;at<pending.size();++at){
      if(stop.stop_requested()){fail(err,errc::unsupported,at,"productive SPR inside membership cancelled");return failure();}
      const auto id=pending[at];++report.region_nodes;
      if(main.node_at(id).kind==node_kind::leaf)++report.region_leaves;
      uint64_t seen{};
      for(auto edge=main.node_at(id).first_child;edge!=spr_no_id;edge=main.edge_at(edge).next){
        if(stop.stop_requested()){fail(err,errc::unsupported,edge,"productive SPR inside membership cancelled");return failure();}
        if(edge>=main.edge_slots()||++seen>main.node_at(id).child_count){
          fail(err,errc::invalid_graph,id,"productive SPR inside child list differs");return failure();}
        const auto child=main.edge_at(edge).child;
        if(!main.edge_at(edge).active||main.edge_at(edge).parent!=id||child>=main.node_slots()||
           !main.node_at(child).active||main.node_at(child).parent_edge!=edge||region_members[size_t(child)]){
          fail(err,errc::invalid_graph,edge,"productive SPR inside membership repeats or is stale");return failure();}
        region_members[size_t(child)]=1;controller.note_copy(sizeof(uint8_t));
        if(!put(pending,child,controller,err))return failure();
      }
      if(seen!=main.node_at(id).child_count){fail(err,errc::invalid_graph,id,"productive SPR inside degree differs");return failure();}
    }
    // One admission scan establishes the ordinary stable-ID source order.
    // Later passes visit only these members plus monotonically appended grafts.
    for(uint64_t id=0;id<main.node_slots();++id){
      if(stop.stop_requested()){fail(err,errc::unsupported,id,"productive SPR inside source order cancelled");return failure();}
      if(region_members[size_t(id)]&&!put(region_ids,id,controller,err))return failure();
    }
  }
  working_fitch_detail::scan_index index{*job.lanes[0].memory,options.max_commits,options.wide_regions};
  working_fitch_detail::scan_index::query_lane queries[64]{},coordinator{};
  const bool prepared=options.event_baseline?
    index.prepare_sparse_events(main,job.algorithm,working_fitch_leaf_access::stream,report.preparation,err,stop):
    index.prepare(main,job.algorithm,working_fitch_leaf_access::stream,report.preparation,err,nullptr,stop);
  if(!prepared)return failure();
  report.prepare_ns=clock_ns()-before;if(!add(report.prepare_ns,priority_preflight_ns,err))return failure();report.score_known=true;
  report.initial_score=report.score=index.baseline_score();report.initial_ua_score=report.ua_score=index.baseline_ua_score();
  for(size_t i=0;i<job.lane_count;++i)if(!index.bind_lane(main,*job.lanes[i].memory,queries[i],err))return failure();
  if(!index.bind_lane(main,*job.lanes[0].memory,coordinator,err))return failure();
  buffer<uint64_t> sources{controller,true},changed_path{controller,true},tail_sources{controller,true};
  buffer<uint64_t> neutral_sources{controller,true},neutral_cohort{controller,true};
  buffer<uint64_t> zero_children{controller,true},interleaved_sources{controller,true},normalization_parents{controller,true};
  buffer<cohort_parent> cohort_parents{controller,true};
  buffer<candidate> candidates{controller,true};buffer<uint8_t> active{controller,true},next{controller,true},no_gain_sources{controller,true};
  buffer<ancestor_mark> ancestors{controller,true};buffer<uint64_t> visited{controller,true};buffer<visit> queue{controller,true};
  uint64_t generation{},visit_generation{};bool full=true,finished{};
  bool neutral_phase{},escape_pending{};
  if(options.neutral_pulses)report.neutral_rng_state=options.neutral_seed;
  // Only committed SPR edits change MAIN outside normalize(). Its finite
  // accepted-move ordinal is an exact version token, independent of scores/IDs.
  uint64_t normalized_version{spr_no_id};
  // Call-local reuse of completed no-gain source scans, never a topology or
  // assignment cache. Only an unchanged immediate FULL fallback may consume it.
  struct no_gain_basis {
    const graph* source{};uint64_t epoch{},slots{},live{},root{},tree_root{};bool ready{};
  } no_gain{};
  const auto invalidate_no_gain=[&]() noexcept {no_gain={};};
  const auto boundary=[&](bool traversal=true) noexcept {
    if(stop.stop_requested()){fail(err,errc::unsupported,report.accepted_moves,"productive SPR cancelled at a joined boundary");return true;}
    if(report.accepted_moves==options.max_commits){report.stop=radius_spr_optimizer_stop::commit_limit;return true;}
    if(traversal&&report.sources_visited==options.max_source_visits){report.stop=radius_spr_optimizer_stop::source_limit;return true;}
    if(traversal&&report.pairs_considered==options.max_pairs){report.stop=radius_spr_optimizer_stop::pair_limit;return true;}
    if(options.max_scan_ns&&clock_ns()-started>=options.max_scan_ns){report.stop=radius_spr_optimizer_stop::time_limit;return true;}
    return false;
  };
  const auto parent=[&](uint64_t id) noexcept {const auto edge=main.node_at(id).parent_edge;
    return edge==spr_no_id?spr_no_id:main.edge_at(edge).parent;};
  const auto proper_source=[&](uint64_t id) noexcept {
    return id<main.node_slots()&&main.node_at(id).active&&id!=main.root()&&id!=main.tree_root()&&
      (!regional||(id<region_members.size()&&region_members[size_t(id)]&&id!=inside_root));
  };
  const auto current_pair=[&](candidate& value) noexcept {
    changed_path.clear();
    if(value.src>=main.node_slots()||value.dst>=main.node_slots()||!main.node_at(value.src).active||
       !main.node_at(value.dst).active||value.src==main.root()||value.dst==main.root()||value.src==main.tree_root()||value.src==value.dst)return false;
    if(regional&&(!proper_source(value.src)||!proper_source(value.dst)))return false;
    const auto source_parent=parent(value.src);
    if(source_parent==parent(value.dst)&&main.node_at(source_parent).child_count==2)return false;
    if(generation==__UINT64_MAX__){fail(err,errc::overflow,0,"productive SPR ancestor generation exhausted");return false;}
    ++generation;if(!ancestors.resize(size_t(main.node_slots()),err))return false;
    uint64_t depth{};
    for(auto id=value.src;id!=spr_no_id;id=parent(id)){
      if(depth>main.live_node_count()){fail(err,errc::invalid_graph,id,"productive SPR MAIN ancestor cycle");return false;}
      ancestors[size_t(id)]={generation,depth++};
    }
    depth=0;uint64_t lca=spr_no_id;
    for(auto id=value.dst;id!=spr_no_id;id=parent(id)){
      if(depth>main.live_node_count()){fail(err,errc::invalid_graph,id,"productive SPR destination ancestor cycle");return false;}
      if(ancestors[size_t(id)].generation==generation){lca=id;break;}++depth;
    }
    if(lca==spr_no_id||lca==value.src)return false;
    if(lca==value.dst){
      // MAT names L=parent(B), but the canonical edited branch ends at B.
      // A real-root B would name the synthetic UA, outside this mapped family.
      if(!options.include_ancestors||value.dst==main.tree_root()||
         (value.dst==source_parent&&main.node_at(source_parent).child_count==2)||
         ancestors[size_t(lca)].depth>options.radius)return false;
    }else{
      const auto distance=ancestors[size_t(lca)].depth+depth;
      if(distance>options.radius+1)return false;
    }
    value.lca=lca;
    for(auto id=value.src;id!=lca;id=parent(id))if(!put(changed_path,id,controller,err))return false;
    for(auto id=value.dst;id!=lca;id=parent(id))if(!put(changed_path,id,controller,err))return false;
    return put(changed_path,lca,controller,err);
  };
  const auto mark_neighborhood=[&](uint64_t extra_seed) noexcept {
    if(!options.changed_neighborhood)return true;
    if(!next.resize(size_t(main.node_slots()),err)||!visited.resize(size_t(main.node_slots()),err))return false;
    if(visit_generation==__UINT64_MAX__)return fail(err,errc::overflow,0,"productive SPR neighborhood generation exhausted");
    ++visit_generation;queue.clear();
    const auto enqueue=[&](uint64_t id,uint64_t depth) noexcept {
      if(id==spr_no_id||id>=main.node_slots()||!main.node_at(id).active||visited[size_t(id)]==visit_generation)return true;
      if(regional&&(id>=region_members.size()||!region_members[size_t(id)]))return true;
      visited[size_t(id)]=visit_generation;if(!next[size_t(id)]){next[size_t(id)]=1;++report.changed_nodes;}
      return put(queue,visit{id,depth},controller,err);
    };
    for(const auto id:changed_path)if(!enqueue(id,0))return false;
    if(!enqueue(extra_seed,0))return false;
    for(size_t at=0;at<queue.size();++at){
      if(stop.stop_requested())return fail(err,errc::unsupported,at,"productive SPR changed-neighborhood marking cancelled");
      const auto point=queue[at];++report.neighborhood_visits;
      if(point.depth==options.radius+1)continue;
      if(!enqueue(parent(point.id),point.depth+1))return false;
      for(auto edge=main.node_at(point.id).first_child;edge!=spr_no_id;edge=main.edge_at(edge).next)
        if(!enqueue(main.edge_at(edge).child,point.depth+1))return false;
    }
    return true;
  };
  const auto accept=[&](candidate& value) noexcept ->int {
    err={};if(!current_pair(value)){if(err.code!=errc::none)return -1;++report.candidates_invalid;return 0;}
    before=clock_ns();
    uint64_t score{},ua{};working_fitch_index_metrics observed{};++report.candidates_revalidated;
    const bool ancestor=value.lca==value.dst;if(ancestor)++report.ancestor_revalidated;
    const bool scored=coordinator.score_virtual_destination(main,value.src,value.dst,job.algorithm,observed,score,ua,err,stop,options.include_ancestors);
    report.revalidation_ns+=clock_ns()-before;
    if(!merge(report.revalidation,observed,err))return -1;
    if(!scored||(value.epoch==index.epoch()&&score!=value.total)){
      if(scored)fail(err,errc::invalid_graph,value.src,"productive SPR current source TOTAL differs from exact virtual revalidation");
      return -1;
    }
    if(score>report.score||(!neutral_phase&&score==report.score)){++report.candidates_rejected;return 0;}
    // Stage the one appended graft's membership before publishing a trial.
    // A failed allocation cannot leave committed topology outside this bank.
    if(regional){
      if(main.node_slots()>=__SIZE_MAX__||region_ids.size()==__SIZE_MAX__){
        fail(err,errc::overflow,main.node_slots(),"productive SPR inside membership extent overflows");return -1;}
      const auto remaining=options.max_commits-report.accepted_moves;
      if(main.node_slots()+1>region_members.capacity()){
        const auto old=uint64_t(region_members.capacity()),extra=old<remaining?old:remaining;
        uint64_t capacity{};
        if(!checked_add(old,extra,capacity)||capacity>__SIZE_MAX__){
          fail(err,errc::overflow,old,"productive SPR inside membership growth overflows");return -1;}
        if(capacity<main.node_slots()+1)capacity=main.node_slots()+1;
        if(!region_members.reserve(size_t(capacity),err))return -1;
      }
      if(region_ids.size()==region_ids.capacity()){
        const auto old=uint64_t(region_ids.capacity()),extra=old<remaining?old:remaining;
        uint64_t capacity{};
        if(!checked_add(old,extra,capacity)||capacity>__SIZE_MAX__){
          fail(err,errc::overflow,old,"productive SPR inside source growth overflows");return -1;}
        if(capacity<=region_ids.size())capacity=region_ids.size()+1;
        if(!region_ids.reserve(size_t(capacity),err))return -1;
      }
      if(!region_members.resize(size_t(main.node_slots()+1),err))return -1;
    }
    spr_result move{};spr_trial_token token{};before=clock_ns();
    if(grammar)++report.grammar_trials;
    const bool began=grammar?main.begin_grammar_trial(value.src,value.dst,move,token,err):
      main.begin_trial(value.src,value.dst,move,token,err);
    report.revalidation_ns+=clock_ns()-before;
    if(!began){
      // Grammar plans consume freshly validated, exactly re-priced pairs. A
      // disagreement is an engine failure and cannot support a plateau.
      if(!grammar&&err.code==errc::invalid_graph){err={};++report.candidates_invalid;return 0;}
      return -1;
    }
    auto next_inside_root=inside_root;
    if(regional){
      if(move.suppressed&&move.old_parent==inside_root)next_inside_root=move.bridge_child;
      if(move.new_parent>=region_members.size()||next_inside_root>=main.node_slots()||
         !main.node_at(next_inside_root).active||!region_members[size_t(next_inside_root)]||
         parent(next_inside_root)!=outside_parent||!main.node_at(outside_parent).active){
        error ignored{};fail(err,errc::invalid_graph,inside_root,"productive SPR trial crossed its inside boundary");
        const auto original=err;(void)main.rollback_scratch_trial(token,ignored);err=original;return -1;
      }
    }
    coordinator.retire_binding();working_fitch_index_promotion_metrics promoted{};before=clock_ns();
    if(!index.promote_trial(main,move,job.algorithm,score,ua,promoted,err,&coordinator,stop)){
      report.promotion_ns+=clock_ns()-before;error original=err,ignored{};(void)main.rollback_scratch_trial(token,ignored);
      (void)merge(report.maintenance,promoted,ignored);err=original;return -1;
    }
    report.promotion_ns+=clock_ns()-before;
    if(!main.commit_trial(token,err))return -1;
    if(regional){
      region_members[size_t(move.new_parent)]=1;controller.note_copy(sizeof(uint8_t));
      (void)region_ids.push(move.new_parent,err); // Capacity admitted before begin_trial.
      controller.note_copy(sizeof(uint64_t));
      if(next_inside_root!=inside_root)++report.region_rebases;
      inside_root=report.region_root=next_inside_root;
    }
    invalidate_no_gain();
    const auto previous_score=report.score,previous_ua=report.ua_score;
    ++report.accepted_moves;++report.promotions;report.last_move=move;report.score=score;report.ua_score=ua;
    const bool neutral=score==previous_score;
    if(grammar){++report.grammar_commits;if(neutral)++report.grammar_neutral_commits;}
    if(neutral){++report.neutral_commits;escape_pending=true;}
    else{
      ++report.strict_improvements;
      if(escape_pending){++report.neutral_escapes;escape_pending=false;}
    }
    if(ancestor)++report.ancestor_accepted_moves;
    if(job.accepted)job.accepted(job.accepted_context,{move,report.accepted_moves,previous_score,previous_ua,score,ua,clock_ns()-started,
      neutral,neutral_phase?report.neutral_pulses_started:0});
    if(!merge(report.maintenance,promoted,err))return -1;
    for(size_t i=0;i<job.lane_count;++i)if(!index.rebind_promoted_lane(main,queries[i],err))return -1;
    if(!index.bind_lane(main,*job.lanes[0].memory,coordinator,err)||!mark_neighborhood(move.new_parent))return -1;
    return 1;
  };
  const auto normalize=[&](uint64_t boundary_id,bool& changed) noexcept {
    changed=false;
    if(!options.normalize_zero_edges)return true;
    if(boundary()){if(stop.stop_requested())return false;finished=true;return true;}
    if(normalized_version==report.accepted_moves)return true;
    normalization_observation paid{report,controller,*job.lanes[0].memory};
    ++report.normalization_attempts;
    const auto preserved_score=report.score,preserved_ua=report.ua_score;
    report.normalization_before_score=preserved_score;report.normalization_before_ua=preserved_ua;
    report.normalization_after_score=report.normalization_after_ua=0;
    if(report.normalization_work>options.max_publication_work)
      return fail(err,errc::overflow,0,"normalization materialization allowance is invalid");
    ordinary_zero_traceback_detail::trace_metrics traced{};
    bool traced_okay{};
    {
      working_fitch_detail::sparse_publication_view view{};
      if(!index.publication_view(main,view,err))return false;
      traced_okay=ordinary_zero_traceback_detail::collect_zero_internal_children(main,view,controller,
        options.max_publication_work-report.normalization_work,zero_children,traced,err,stop);
    }
    if(!add(report.normalization_work,traced.work,err)||
       !add(report.normalization_trace_copy_bytes,traced.copy_bytes,err)||
       !add(report.normalization_genome.branch_visits,traced.genome.branch_visits,err)||
       !add(report.normalization_genome.leaf_visits,traced.genome.leaf_visits,err)||
       !add(report.normalization_genome.shared_subtrees_skipped,traced.genome.shared_subtrees_skipped,err)||
       !add(report.normalization_genome.shared_entries_skipped,traced.genome.shared_entries_skipped,err))return false;
    if(!traced_okay)return false;
    if(!traced.completed)return fail(err,errc::invalid_graph,boundary_id,"zero traceback returned without a complete witness");
    if(traced.total!=preserved_score||traced.ua_score!=preserved_ua)
      return fail(err,errc::invalid_graph,boundary_id,"zero traceback disagrees with current TOTAL/UA");
    if(!add(report.normalization_planned_edges,zero_children.size(),err))return false;
    if(zero_children.empty()){
      report.normalization_after_score=preserved_score;report.normalization_after_ua=preserved_ua;
      ++report.normalization_completed;normalized_version=report.accepted_moves;return true;
    }
    for(size_t i=0;i<job.lane_count;++i)queries[i].retire_binding();
    coordinator.retire_binding();invalidate_no_gain();report.score_known=false;
    working_fitch_detail::scan_index::event_leaf_reuse saved_leaves{*job.lanes[0].memory};
    if(options.event_baseline){
      uint64_t metadata_work{};
      const bool detached=index.detach_event_leaves(main,saved_leaves,
        options.max_publication_work-report.normalization_work,metadata_work,err,stop);
      if(!add(report.normalization_work,metadata_work,err)||!detached)return false;
    }else index.release();
    normalization_parents.clear();
    for(const auto child:zero_children){
      if(boundary_id&&options.changed_neighborhood){
        const auto incoming=main.node_at(child).parent_edge;
        if(incoming==spr_no_id||incoming>=main.edge_slots())
          return fail(err,errc::invalid_graph,child,"normalization frontier incoming edge is absent");
        if(!put(normalization_parents,main.edge_at(incoming).parent,controller,err))return false;
      }
      spr_contraction_metrics contraction{};
      const bool contracted=main.contract_internal(child,options.max_publication_work-report.normalization_work,contraction,err,stop);
      if(contraction.completed){
        ++report.normalization_contractions;if(!boundary_id)++report.normalization_initial_contractions;
        if(job.normalized)job.normalized(job.accepted_context,{child,report.normalization_contractions,boundary_id,
          preserved_score,preserved_ua,preserved_score,preserved_ua});
      }
      if(!add(report.normalization_work,contraction.work,err)||
         !add(report.normalization_reparented_edges,contraction.child_edges_reparented,err)||
         !add(report.normalization_splice_ns,contraction.total_ns,err))return false;
      if(!contracted)return false;
    }
    if(report.accepted_moves>options.max_commits)
      return fail(err,errc::overflow,boundary_id,"normalization accepted-move count exceeds its growth plan");
    if(!index.narrow_growth_plan(options.max_commits-report.accepted_moves,err))return false;
    working_fitch_index_metrics rebuilt{};++report.normalization_reprepare_attempts;const auto began=clock_ns();
    uint64_t metadata_work{};
    const bool prepared_again=options.event_baseline?
      index.prepare_sparse_events_reusing(main,job.algorithm,working_fitch_leaf_access::stream,saved_leaves,
        options.max_publication_work-report.normalization_work,metadata_work,rebuilt,err,stop):
      index.prepare(main,job.algorithm,working_fitch_leaf_access::stream,rebuilt,err,nullptr,stop);
    if(!add(report.normalization_work,metadata_work,err)||
       !add(report.normalization_reprepare_ns,clock_ns()-began,err)||
       !merge_preparation(report.normalization_preparation,rebuilt,err))return false;
    if(!prepared_again)return false;
    if(index.baseline_score()!=preserved_score||index.baseline_ua_score()!=preserved_ua)
      return fail(err,errc::invalid_graph,boundary_id,"zero contraction rebase changed TOTAL/UA");
    for(size_t i=0;i<job.lane_count;++i)if(!index.bind_lane(main,*job.lanes[i].memory,queries[i],err))return false;
    if(!index.bind_lane(main,*job.lanes[0].memory,coordinator,err))return false;
    report.score_known=true;report.normalization_after_score=preserved_score;report.normalization_after_ua=preserved_ua;
    ++report.normalization_reprepares;++report.normalization_completed;
    normalized_version=report.accepted_moves;
    if(boundary_id&&options.changed_neighborhood){
      // Scheduling only: seed surviving splice parents and all their current
      // children (including adopted children), then expand on the rebound tree.
      // This union is deliberately heuristic; it never certifies completeness.
      changed_path.clear();
      if(normalization_parents.size()>1)ogi::sort_in_place(normalization_parents.data(),
        normalization_parents.data()+normalization_parents.size(),[](uint64_t a,uint64_t b) noexcept{return a<b;});
      uint64_t previous=spr_no_id;
      for(const auto id:normalization_parents){
        if(stop.stop_requested())return fail(err,errc::unsupported,id,"normalization frontier cancelled");
        if(id==previous)continue;previous=id;
        if(id>=main.node_slots()||!main.node_at(id).active)continue;
        if(!put(changed_path,id,controller,err))return false;
        for(auto edge=main.node_at(id).first_child;edge!=spr_no_id;edge=main.edge_at(edge).next){
          if(stop.stop_requested())return fail(err,errc::unsupported,id,"normalization child frontier cancelled");
          if(!put(changed_path,main.edge_at(edge).child,controller,err))return false;
        }
      }
      if(!mark_neighborhood(spr_no_id))return false;
    }
    changed=true;return true;
  };
  const auto random_below=[&](uint64_t bound,uint64_t& result) noexcept {
    if(!bound)return fail(err,errc::invalid_graph,0,"neutral SPR draw has empty domain");
    if(bound==1){result=0;return true;}
    const auto threshold=(uint64_t{0}-bound)%bound;
    for(;;){
      if(stop.stop_requested())return fail(err,errc::unsupported,report.accepted_moves,"neutral SPR draw cancelled");
      if(report.neutral_rng_draws==__UINT64_MAX__)
        return fail(err,errc::overflow,0,"neutral SPR RNG draw count overflows");
      report.neutral_rng_state+=0x9e3779b97f4a7c15ULL; // Defined unsigned wrap.
      ++report.neutral_rng_draws;const auto value=neutral_mix(report.neutral_rng_state);
      if(value>=threshold){result=value%bound;return true;}
    }
  };
  uint64_t pulse_best=__UINT64_MAX__,last_gain_pulse{};
  const auto pulse=[&](uint64_t boundary_id) noexcept {
    invalidate_no_gain();report.completed=report.converged=report.regional_converged=false;
    // Measure a pulse only once its follow-up descent has finished. A
    // successful descent renews patience but never replenishes an allowance.
    if(report.score<pulse_best){
      pulse_best=report.score;
      last_gain_pulse=report.neutral_pulses_completed;
    }
    if(report.neutral_pulses_started==options.neutral_pulses||
       (options.neutral_stagnation&&
        report.neutral_pulses_completed-last_gain_pulse>=options.neutral_stagnation)){
      report.stop=radius_spr_optimizer_stop::neutral_pulse_limit;finished=true;return true;
    }
    if(report.neutral_pairs_considered==options.neutral_pairs){
      report.stop=radius_spr_optimizer_stop::neutral_pair_limit;finished=true;return true;
    }
    neutral_phase=true;++report.neutral_pulses_started;
    struct phase_exit {bool& phase;~phase_exit(){phase=false;}} leave{neutral_phase};
    neutral_sources.clear();
    // Fixed once per pulse. Later grafts wait for strict descent or a later
    // pulse. Eligibility is rechecked before each current-source cohort.
    const auto source_count=regional?uint64_t(region_ids.size()):main.node_slots();
    for(uint64_t at=0;at<source_count;++at){
      const auto id=regional?region_ids[size_t(at)]:at;
      if(stop.stop_requested())return fail(err,errc::unsupported,id,"neutral SPR source snapshot cancelled");
      if(proper_source(id)&&
         !put(neutral_sources,id,controller,err))return false;
    }
    for(size_t remaining=neutral_sources.size();remaining>1;--remaining){
      uint64_t chosen{};if(!random_below(remaining,chosen))return false;
      const auto tail=remaining-1;
      if(chosen!=tail){const auto id=neutral_sources[size_t(chosen)];
        neutral_sources[size_t(chosen)]=neutral_sources[tail];neutral_sources[tail]=id;
        controller.note_copy(2*sizeof(uint64_t));}
    }
    uint64_t equal_steps{};size_t cursor{};
    while(cursor<neutral_sources.size()&&equal_steps<options.neutral_steps){
      if(boundary()){if(stop.stop_requested())return false;finished=true;return true;}
      if(report.neutral_pairs_considered==options.neutral_pairs){
        report.stop=radius_spr_optimizer_stop::neutral_pair_limit;finished=true;return true;
      }
      auto remaining_pairs=options.max_pairs-report.pairs_considered;
      const auto neutral_remaining=options.neutral_pairs-report.neutral_pairs_considered;
      if(neutral_remaining<remaining_pairs)remaining_pairs=neutral_remaining;
      const auto remaining_sources=options.max_source_visits-report.sources_visited;
      neutral_cohort.clear();
      while(cursor<neutral_sources.size()&&neutral_cohort.size()<job.lane_count&&
            neutral_cohort.size()<remaining_sources&&neutral_cohort.size()<remaining_pairs){
        const auto id=neutral_sources[cursor++];
        if(!proper_source(id)){
          ++report.sources_skipped;continue;
        }
        if(!put(neutral_cohort,id,controller,err))return false;
      }
      if(neutral_cohort.empty())continue;
      const auto count=neutral_cohort.size();
      if(!candidates.resize(count,err))return false;
      source_job jobs[64]{};
      for(size_t i=0;i<count;++i){
        uint64_t seed{};if(!random_below(__UINT64_MAX__,seed))return false;
        auto& task=jobs[i];task.working=&main;task.index=&index;task.query=&queries[i];
        task.sources=neutral_cohort.data();task.candidates=candidates.data();task.begin=i;task.end=i+1;
        task.radius=options.radius;task.max_pairs=remaining_pairs/count+uint64_t(i<remaining_pairs%count);
        task.strict_upper=report.score;task.epoch=index.epoch();task.algorithm=job.algorithm;
        task.include_ancestors=options.include_ancestors;task.allow_equal=true;task.selection_seed=seed;
        task.inside_root=inside_root;
        task.scan_started_ns=started;task.max_scan_ns=options.max_scan_ns;
        candidates[i]={};
      }
      sampling_spr_batch_metrics batch{};before=clock_ns();
      const bool searched=access::dispatch(executor,jobs,count,batch,err);
      report.search_ns+=clock_ns()-before;++report.source_batches;report.source_jobs+=batch.submitted;
      if(batch.started){++report.joins;++report.drains;}
      bool limited{},time_limited{};
      for(size_t i=0;i<count;++i){const auto& task=jobs[i];
        if(!add(report.sources_visited,task.visited,err)||!add(report.neutral_sources_visited,task.visited,err)||
           !add(report.sources_pruned,task.pruned,err)||!add(report.pairs_considered,task.pairs,err)||
           !add(report.neutral_pairs_considered,task.pairs,err)||!add(report.pairs_exact,task.exact,err)||
           !add(report.pairs_pruned,task.cutoffs,err)||!add(report.pairs_invalid,task.invalid,err)||
           !add(report.regions_pruned,task.regions_pruned,err)||!add(report.pairs_region_skipped,task.pairs_region_skipped,err)||
           !merge(report.search,task.metrics,err))return false;
        limited|=task.limited;time_limited|=task.time_limited;
      }
      if(!searched)return false;
      if(time_limited||(options.max_scan_ns&&clock_ns()-started>=options.max_scan_ns)){
        report.stop=radius_spr_optimizer_stop::time_limit;finished=true;return true;
      }
      // Strict representatives retain TOTAL/src/dst priority. Otherwise choose
      // among seeded per-source neutrals, not among all eligible neutral pairs.
      size_t chosen=count;uint64_t equal_count{};
      for(size_t i=0;i<count;++i){const auto& value=candidates[i];if(!value.found)continue;
        if(!add(report.candidates_retained,1,err))return false;
        if(value.total<report.score){
          if(chosen==count||candidates[chosen].total>=report.score||value.total<candidates[chosen].total||
             (value.total==candidates[chosen].total&&(value.src<candidates[chosen].src||
              (value.src==candidates[chosen].src&&value.dst<candidates[chosen].dst))))chosen=i;
        }else if(value.total==report.score)++equal_count;
      }
      if(chosen==count&&equal_count){
        uint64_t selected{};if(!random_below(equal_count,selected))return false;
        for(size_t i=0;i<count;++i)if(candidates[i].found&&candidates[i].total==report.score){
          if(!selected){chosen=i;break;}--selected;
        }
      }
      bool strict_gain{};
      if(chosen<count){
        if(boundary(false)){if(stop.stop_requested())return false;finished=true;return true;}
        const auto previous=report.score;const auto accepted=accept(candidates[chosen]);
        if(accepted<0)return false;
        if(accepted){strict_gain=report.score<previous;if(!strict_gain)++equal_steps;}
      }
      // Partition exhaustion is a censored prefix even if other lanes leave
      // allowance unused. Actual paid prefixes survive; no retry/refill.
      // A paid candidate may consume the last GLOBAL allowance. Preserve that
      // boundary's stop reason before either a strict restart or pulse stop.
      if(limited&&boundary()){
        if(stop.stop_requested())return false;
        finished=true;return true;
      }
      if(options.neutral_cohort_reuse&&!strict_gain&&!limited&&chosen<count&&equal_steps<options.neutral_steps){
        bool complete_cohort=true;
        for(size_t i=0;i<count;++i)complete_cohort&=jobs[i].completed&&candidates[i].complete;
        if(complete_cohort)for(size_t i=0;i<count;++i){
          if(i==chosen||!candidates[i].found)continue;
          if(equal_steps==options.neutral_steps)break;
          // Extra representatives have no one-paid-prefix exception. Their
          // old scores/radius relations are stale after each committed edit.
          if(boundary()){if(stop.stop_requested())return false;finished=true;return true;}
          if(!add(report.neutral_cohort_reuse_attempts,1,err))return false;
          const auto previous=report.score;const auto accepted=accept(candidates[i]);
          if(accepted<0)return false;
          if(accepted){
            if(!add(report.neutral_cohort_reuse_commits,1,err))return false;
            strict_gain=report.score<previous;if(!strict_gain)++equal_steps;
          }
          if(boundary()){if(stop.stop_requested())return false;finished=true;return true;}
          if(strict_gain)break;
        }
      }
      if(strict_gain)break;
      if(limited){report.stop=radius_spr_optimizer_stop::neutral_pair_limit;finished=true;return true;}
    }
    ++report.neutral_pulses_completed;
    bool normalized{};if(!normalize(boundary_id,normalized))return false;
    // Pulse scans never certify strict no-gain and never seed its reuse bits.
    invalidate_no_gain();full=true;active.clear();return true;
  };
  bool initially_normalized{};
  if(!normalize(0,initially_normalized))return failure();
  for(uint64_t pass=0;pass<options.max_passes&&!finished;++pass){
    if(boundary()){if(stop.stop_requested())return failure();break;}
    ++report.passes_started;if(full)++report.full_passes;else ++report.filtered_passes;
    const auto first_new_slot=main.node_slots(),first_new_region=uint64_t(region_ids.size()),pass_epoch=index.epoch();
    const auto* pass_source=main.source();const auto pass_live=main.live_node_count();
    const auto pass_root=main.root(),pass_tree_root=main.tree_root();
    const bool reuse_no_gain=full&&options.changed_neighborhood&&no_gain.ready&&
      no_gain.source==pass_source&&no_gain.epoch==pass_epoch&&no_gain.slots==first_new_slot&&
      no_gain.live==pass_live&&no_gain.root==pass_root&&no_gain.tree_root==pass_tree_root&&
      no_gain_sources.size()==first_new_slot;
    if(!reuse_no_gain)invalidate_no_gain();
    if(!full){
      // Provisional bits have no authority until this entire filtered pass and
      // its tail finish with no commit/rebase/cutoff on the same basis.
      no_gain_sources.clear();if(!no_gain_sources.resize(size_t(first_new_slot),err))return failure();
    }
    sources.clear();if(!next.resize(size_t(main.node_slots()),err))return failure();
    for(auto& bit:next)bit=0;
    const auto priority_count=pass==0?job.initial_priority_count:size_t{0};
    for(size_t at=0;at<priority_count;++at)
      if(!put(sources,job.initial_priority_sources[at],controller,err))return failure();
    const auto source_count=regional?uint64_t(region_ids.size()):main.node_slots();
    for(uint64_t at=0;at<source_count;++at){
      const auto id=regional?region_ids[size_t(at)]:at;
      if(!proper_source(id))continue;
      if(reuse_no_gain&&no_gain_sources[size_t(id)]){
        if(!add(report.sources_reused,1,err))return failure();
        continue;
      }
      if(!full&&(id>=active.size()||!active[size_t(id)])){++report.sources_skipped;continue;}
      bool prioritized{};
      for(size_t at=0;at<priority_count;++at)if(job.initial_priority_sources[at]==id){prioritized=true;break;}
      if(prioritized)continue;
      if(!put(sources,id,controller,err))return failure();
    }
    if(priority_count){report.initial_priority_applied=true;report.initial_priority_sources=priority_count;}
    // One-shot consumption: any later pass must establish a new exact basis.
    invalidate_no_gain();
    if(!full)report.changed_sources+=sources.size();
    const auto accepts_before=report.accepted_moves;bool pass_complete=true;
    const auto scan_sources=[&](buffer<uint64_t>& pass_sources) noexcept {
      if(!candidates.resize(pass_sources.size(),err))return false;
      for(uint64_t begin=0;begin<pass_sources.size();){
        if(boundary()){if(stop.stop_requested())return false;pass_complete=false;break;}
        // Finish the guided prefix before admitting the ordinary tail. Keep
        // its supplied order rather than applying the normal lane transpose;
        // candidate ranking and all numerical/currentness gates stay common.
        const bool priority_cohort=priority_count&&(&pass_sources==&sources)&&begin<priority_count;
        const auto source_end=priority_cohort?uint64_t(priority_count):uint64_t(pass_sources.size());
        uint64_t end=begin;const auto remaining_sources=options.max_source_visits-report.sources_visited;
        while(end<source_end&&end-begin<options.source_batch&&end-begin<remaining_sources)++end;
        if(end==begin){report.stop=radius_spr_optimizer_stop::source_limit;pass_complete=false;break;}
        // Previously suppressed source IDs can disappear after an earlier batch.
        uint64_t used{};for(auto at=begin;at<end;++at){const auto id=pass_sources[size_t(at)];
          if(proper_source(id))pass_sources[size_t(begin+used++)]=id;else ++report.sources_skipped;}
        if(!used){begin=end;continue;}
        const auto count=used<job.lane_count?size_t(used):job.lane_count;
        source_job jobs[64]{};uint64_t offset{},remaining_pairs=options.max_pairs-report.pairs_considered;
        // Transpose only a fully admitted cohort. Each source visits disjoint
        // lateral subtrees plus distinct ancestors, hence at most liveNodes
        // destinations. Also prove each unchanged lane quota covers its width:
        // the whole-cohort bound alone is insufficient for a remainder lane.
        uint64_t cohort_pairs{};const auto live_nodes=main.live_node_count();
        bool interleave=!priority_cohort&&count>1&&checked_mul(used,live_nodes,cohort_pairs)&&cohort_pairs<=remaining_pairs;
        for(size_t i=0;i<count&&interleave;++i){
          const auto width=used/count+uint64_t(i<used%count);
          const auto quota=remaining_pairs/count+uint64_t(i<remaining_pairs%count);uint64_t lane_pairs{};
          interleave=checked_mul(width,live_nodes,lane_pairs)&&lane_pairs<=quota;
        }
        // A failed loose proof need not disable an otherwise fully admitted
        // radius2 cohort. Count its exact RAW domain on this frozen topology,
        // including the invalid binary bridge. No pruning success is assumed.
        if(!priority_cohort&&!interleave&&count>1&&options.radius==2){
          uint64_t bytes{};
          if(!checked_mul(used,sizeof(cohort_parent),bytes)||bytes>__SIZE_MAX__)
            return fail(err,errc::overflow,used,"productive SPR cohort parent extent overflows");
          cohort_parents.clear();if(!cohort_parents.reserve(size_t(used),err))return false;
          bool exact=true;
          for(uint64_t at=0;at<used;++at){
            const auto id=pass_sources[size_t(begin+at)];
            if(stop.stop_requested())return fail(err,errc::unsupported,id,"productive SPR cohort admission cancelled");
            if(id>=main.node_slots()||!main.node_at(id).active||id==main.root()||id==main.tree_root())
              return fail(err,errc::invalid_graph,id,"productive SPR cohort source is not current/proper");
            const auto edge=main.node_at(id).parent_edge;
            if(edge>=main.edge_slots()||!main.edge_at(edge).active||main.edge_at(edge).child!=id)
              return fail(err,errc::invalid_graph,id,"productive SPR cohort source parent edge is absent");
            const auto p=main.edge_at(edge).parent;
            if(p>=main.node_slots()||!main.node_at(p).active||p==main.root())
              return fail(err,errc::invalid_graph,id,"productive SPR cohort source parent is not proper");
            if(main.node_at(p).child_count<2){exact=false;break;} // Keep the old layout/error route.
            if(!put(cohort_parents,cohort_parent{p,0},controller,err))return false;
          }
          if(exact){
            if(stop.stop_requested())return fail(err,errc::unsupported,begin,"productive SPR cohort sort cancelled");
            ogi::sort_in_place(cohort_parents.data(),cohort_parents.data()+cohort_parents.size(),
              [](const cohort_parent& a,const cohort_parent& b) noexcept{return a.id<b.id;});
            if(stop.stop_requested())return fail(err,errc::unsupported,begin,"productive SPR cohort sort cancelled");
            size_t distinct{};
            for(size_t at=0;at<cohort_parents.size();++at){
              if(stop.stop_requested())return fail(err,errc::unsupported,at,"productive SPR cohort deduplication cancelled");
              if(distinct&&cohort_parents[distinct-1].id==cohort_parents[at].id)continue;
              if(distinct!=at){cohort_parents[distinct]=cohort_parents[at];controller.note_copy(sizeof(cohort_parent));}
              ++distinct;
            }
            if(!cohort_parents.resize(distinct,err))return false;
            for(auto& entry:cohort_parents){
              uint64_t seen{},sum{};
              for(auto edge=main.node_at(entry.id).first_child;edge!=spr_no_id;edge=main.edge_at(edge).next){
                if(stop.stop_requested())return fail(err,errc::unsupported,entry.id,"productive SPR cohort degree sum cancelled");
                if(edge>=main.edge_slots()||++seen>main.node_at(entry.id).child_count)
                  return fail(err,errc::invalid_graph,entry.id,"productive SPR cohort child list exceeds its degree");
                const auto& child=main.edge_at(edge);
                if(!child.active||child.parent!=entry.id||child.child>=main.node_slots()||
                    !main.node_at(child.child).active||main.node_at(child.child).parent_edge!=edge)
                  return fail(err,errc::invalid_graph,edge,"productive SPR cohort child association differs");
                if(!add(sum,main.node_at(child.child).child_count,err))return false;
              }
              if(seen!=main.node_at(entry.id).child_count)
                return fail(err,errc::invalid_graph,entry.id,"productive SPR cohort child count differs");
              entry.child_degrees=sum;controller.note_copy(sizeof(uint64_t));
            }
            uint64_t lane_bounds[64]{};cohort_pairs=0;
            for(uint64_t at=0;at<used;++at){
              const auto id=pass_sources[size_t(begin+at)],p=parent(id);
              if(stop.stop_requested())return fail(err,errc::unsupported,id,"productive SPR cohort bound cancelled");
              size_t low{},high=cohort_parents.size();
              while(low<high){const auto middle=low+(high-low)/2;
                if(cohort_parents[middle].id<p)low=middle+1;else high=middle;}
              if(low==cohort_parents.size()||cohort_parents[low].id!=p||
                  cohort_parents[low].child_degrees<main.node_at(id).child_count)
                return fail(err,errc::invalid_graph,id,"productive SPR cohort parent sum is absent/too small");
              const auto degree=main.node_at(p).child_count;
              uint64_t bound=degree-1;
              if(!add(bound,cohort_parents[low].child_degrees-main.node_at(id).child_count,err))return false;
              if(p!=main.tree_root()){
                const auto edge=main.node_at(p).parent_edge;
                if(edge>=main.edge_slots()||!main.edge_at(edge).active||main.edge_at(edge).child!=p)
                  return fail(err,errc::invalid_graph,p,"productive SPR cohort grandparent edge is absent");
                const auto grand=main.edge_at(edge).parent;
                if(grand>=main.node_slots()||!main.node_at(grand).active||grand==main.root()||!main.node_at(grand).child_count)
                  return fail(err,errc::invalid_graph,p,"productive SPR cohort grandparent is absent");
                if(!add(bound,main.node_at(grand).child_count-1,err))return false;
                if(options.include_ancestors){
                  if(degree!=2&&!add(bound,1,err))return false;
                  if(grand!=main.tree_root()&&!add(bound,1,err))return false;
                }
              }
              if(bound>live_nodes)return fail(err,errc::invalid_graph,id,"productive SPR radius2 domain exceeds its tree");
              if(!add(cohort_pairs,bound,err)||!add(lane_bounds[size_t(at%count)],bound,err))return false;
            }
            interleave=cohort_pairs<=remaining_pairs;
            for(size_t i=0;i<count&&interleave;++i){
              const auto quota=remaining_pairs/count+uint64_t(i<remaining_pairs%count);
              interleave=lane_bounds[i]<=quota;
            }
          }
          cohort_parents.clear(); // Capacity only survives; no cross-basis count authority.
        }
        if(interleave){
          uint64_t copied{};if(!checked_mul(used,sizeof(uint64_t),copied))
            return fail(err,errc::overflow,used,"productive SPR source transpose bytes overflow");
          interleaved_sources.clear();if(!interleaved_sources.reserve(size_t(used),err))return false;
          for(size_t lane=0;lane<count;++lane)for(uint64_t at=lane;at<used;at+=count)
            if(!put(interleaved_sources,pass_sources[size_t(begin+at)],controller,err))return false;
          for(uint64_t at=0;at<used;++at)pass_sources[size_t(begin+at)]=interleaved_sources[size_t(at)];
          controller.note_copy(copied);
        }
        for(size_t i=0;i<count;++i){auto& task=jobs[i];const auto width=used/count+uint64_t(i<used%count);
          task.working=&main;task.index=&index;task.query=&queries[i];task.sources=pass_sources.data();task.candidates=candidates.data();
          task.begin=begin+offset;task.end=task.begin+width;offset+=width;task.radius=options.radius;
          task.max_pairs=remaining_pairs/count+uint64_t(i<remaining_pairs%count);task.strict_upper=report.score;task.epoch=index.epoch();task.algorithm=job.algorithm;task.include_ancestors=options.include_ancestors;
          task.inside_root=inside_root;
          task.scan_started_ns=started;task.max_scan_ns=options.max_scan_ns;
          for(auto at=task.begin;at<task.end;++at)candidates[size_t(at)]={};
        }
        sampling_spr_batch_metrics batch{};before=clock_ns();const bool searched=access::dispatch(executor,jobs,count,batch,err);
        report.search_ns+=clock_ns()-before;++report.source_batches;report.source_jobs+=batch.submitted;
        if(batch.started){++report.joins;++report.drains;}
        bool limited{},time_limited{};
        for(size_t i=0;i<count;++i){const auto& task=jobs[i];
          if(!add(report.sources_visited,task.visited,err)||!add(report.sources_pruned,task.pruned,err)||
             !add(report.pairs_considered,task.pairs,err)||!add(report.pairs_exact,task.exact,err)||
             !add(report.pairs_pruned,task.cutoffs,err)||!add(report.pairs_invalid,task.invalid,err)||
             !add(report.regions_pruned,task.regions_pruned,err)||!add(report.pairs_region_skipped,task.pairs_region_skipped,err)||
             !merge(report.search,task.metrics,err))return false;
          limited|=task.limited;time_limited|=task.time_limited;
        }
        if(!searched)return false;
        if(time_limited||(options.max_scan_ns&&clock_ns()-started>=options.max_scan_ns)){
          report.stop=radius_spr_optimizer_stop::time_limit;pass_complete=false;finished=true;return true;
        }
        if(!full&&report.accepted_moves==accepts_before&&index.epoch()==pass_epoch){
          // Mark only complete scans with NO improving candidate, before the
          // candidate array is sorted. A rejected/invalid found move is not a
          // no-gain proof and will be freshly searched by the full fallback.
          for(size_t i=0;i<count;++i){const auto& task=jobs[i];
            if(task.visited>task.end-task.begin)
              return fail(err,errc::invalid_graph,task.visited,"no-gain source coverage exceeds its joined range");
            for(auto at=task.begin;at<task.begin+task.visited;++at){
              const auto& value=candidates[size_t(at)];const auto id=pass_sources[size_t(at)];
              if(value.complete&&!value.found){
                if(id>=no_gain_sources.size())
                  return fail(err,errc::invalid_graph,id,"no-gain source coverage exceeds its basis");
                if(!no_gain_sources[size_t(id)]){no_gain_sources[size_t(id)]=1;controller.note_copy(sizeof(uint8_t));}
              }
            }
          }
        }
        ogi::sort_in_place(candidates.data()+size_t(begin),candidates.data()+size_t(begin+used),
          [](const candidate& a,const candidate& b) noexcept {
            if(a.found!=b.found)return a.found;
            return a.total<b.total||(a.total==b.total&&(a.src<b.src||(a.src==b.src&&a.dst<b.dst)));
          });
        for(auto at=begin;at<begin+used;++at){auto& value=candidates[size_t(at)];if(!value.found)continue;
          ++report.candidates_retained;
          if(boundary(false)){if(stop.stop_requested())return false;pass_complete=false;finished=true;break;}
          const auto accepted=accept(value);if(accepted<0)return false;
          if(!accepted&&value.epoch!=index.epoch()&&proper_source(value.src)&&
             report.sources_visited<options.max_source_visits&&report.pairs_considered<options.max_pairs){
            ++report.candidates_recycled;source_job retry{};candidate current{};const uint64_t source=value.src;
            retry.working=&main;retry.index=&index;retry.query=&coordinator;retry.sources=&source;retry.candidates=&current;
            retry.end=1;retry.radius=options.radius;retry.max_pairs=options.max_pairs-report.pairs_considered;
            retry.strict_upper=report.score;retry.epoch=index.epoch();retry.algorithm=job.algorithm;retry.include_ancestors=options.include_ancestors;
            retry.inside_root=inside_root;
            retry.scan_started_ns=started;retry.max_scan_ns=options.max_scan_ns;
            before=clock_ns();const bool recycled=run_source_job(retry,stop);report.search_ns+=clock_ns()-before;
            if(!add(report.sources_visited,retry.visited,err)||!add(report.sources_pruned,retry.pruned,err)||
               !add(report.pairs_considered,retry.pairs,err)||!add(report.pairs_exact,retry.exact,err)||
               !add(report.pairs_pruned,retry.cutoffs,err)||!add(report.pairs_invalid,retry.invalid,err)||
             !add(report.regions_pruned,retry.regions_pruned,err)||!add(report.pairs_region_skipped,retry.pairs_region_skipped,err)||
             !merge(report.search,retry.metrics,err))return false;
            if(!recycled)return false;
            if(retry.time_limited||(options.max_scan_ns&&clock_ns()-started>=options.max_scan_ns)){
              report.stop=radius_spr_optimizer_stop::time_limit;pass_complete=false;finished=true;return true;
            }
            limited|=retry.limited;
            if(current.found){const auto result=accept(current);if(result<0)return false;}
          }
        }
        begin=end;
        if(limited){report.stop=radius_spr_optimizer_stop::pair_limit;pass_complete=false;finished=true;break;}
        if(finished)break;
      }
      return true;
    };
    if(!scan_sources(sources))return failure();
    if(pass_complete&&options.new_graft_tail){
      tail_sources.clear();
      if(!add(report.graft_tail_snapshots,1,err))return failure();
      // Snapshot once after the original source list and all joined work. New
      // nodes appended while consuming this tail cannot extend its generation.
      const auto last_new_slot=regional?uint64_t(region_ids.size()):main.node_slots();
      for(auto at=regional?uint64_t(first_new_region):first_new_slot;at<last_new_slot;++at){
        const auto id=regional?region_ids[size_t(at)]:at;
        if(stop.stop_requested()){
          fail(err,errc::unsupported,id,"productive SPR graft-tail snapshot cancelled");return failure();
        }
        if(!proper_source(id))continue;
        if(!put(tail_sources,id,controller,err)||!add(report.graft_tail_sources,1,err))return failure();
      }
      const auto prior_sources=report.sources_visited,prior_pairs=report.pairs_considered,prior_accepts=report.accepted_moves;
      const bool tail_okay=scan_sources(tail_sources);
      if(!add(report.graft_tail_sources_visited,report.sources_visited-prior_sources,err)||
         !add(report.graft_tail_pairs,report.pairs_considered-prior_pairs,err)||
         !add(report.graft_tail_accepted_moves,report.accepted_moves-prior_accepts,err))return failure();
      if(!tail_okay)return failure();
      if(pass_complete&&!add(report.graft_tail_completed,1,err))return failure();
    }
    bool normalized{};
    if(pass_complete&&!normalize(pass+1,normalized))return failure();
    if(finished)pass_complete=false;
    if(pass_complete)++report.passes_completed;
    if(!pass_complete){invalidate_no_gain();break;}
    if(!full&&report.accepted_moves==accepts_before&&!normalized&&
       pass_source==main.source()&&pass_epoch==index.epoch()&&first_new_slot==main.node_slots()&&
       pass_live==main.live_node_count()&&pass_root==main.root()&&pass_tree_root==main.tree_root()){
      no_gain={pass_source,pass_epoch,first_new_slot,pass_live,pass_root,pass_tree_root,true};
    }else invalidate_no_gain();
    if(normalized){
      // A filtered frontier is a heuristic, not an unaffected-source proof.
      // A no-gain filtered pass ALWAYS returns to FULL before convergence.
      full=!options.changed_neighborhood||report.accepted_moves==accepts_before;
      if(full)active.clear();
      else{auto swap=ogi::move(active);active=ogi::move(next);next=ogi::move(swap);}
      continue;
    }
    if(report.accepted_moves==accepts_before){
      if(full){
        ++report.strict_plateaus;
        if(options.max_radius&&!report.neutral_pulses_started&&options.radius<options.max_radius){
          // Index responses are radius-independent. Only eligibility changes.
          options.radius=options.radius>options.max_radius/2?options.max_radius:options.radius*2;
          report.effective_radius=options.radius;++report.radius_growths;
          invalidate_no_gain();full=true;active.clear();
        }else if(!options.neutral_pulses){
          report.completed=true;report.converged=!regional;report.regional_converged=regional;
          report.stop=regional?radius_spr_optimizer_stop::regional_plateau:radius_spr_optimizer_stop::full_plateau;finished=true;
        }
        else if(!pulse(pass+1))return failure();
      }
      else full=true;
    }else{full=!options.changed_neighborhood;auto swap=ogi::move(active);active=ogi::move(next);next=ogi::move(swap);}
  }
  if(stop.stop_requested())return failure();
  if(report.stop==radius_spr_optimizer_stop::none)report.stop=radius_spr_optimizer_stop::pass_limit;
  for(size_t i=0;i<job.lane_count;++i)queries[i].retire_binding();
  coordinator.retire_binding();
  working_fitch_detail::sparse_publication_view view{};
  if(!index.publication_view(main,view,err))return failure();
  if(report.normalization_work>options.max_publication_work){
    fail(err,errc::overflow,0,"final materialization allowance is invalid");return failure();
  }
  spr_publication_detail::metrics publication{};before=clock_ns();
  const bool published=spr_publication_detail::publish(main,view,*job.output,job.output_options,controller,
    options.max_publication_work-report.normalization_work,publication,err,stop);
  report.publication_ns=clock_ns()-before;report.assignment=publication.assignment;report.verification=publication.verification;
  if(!add(report.materialization_work,publication.work,err))return failure();
  if(!published)return failure();
  report.published=true;report.improved=report.score<report.initial_score;job.status=sampling_job_status::succeeded;err={};return true;
}
} // namespace matsen::radius_spr_optimizer_detail
