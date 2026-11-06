#include "rs_spr_descent_session_internal.hpp"
#include "rs_spr_execution_internal.hpp"
#include "rs_fold_internal.hpp"

namespace ogi_phylo {
namespace {
bool accumulate(uint64_t& value,uint64_t count,error& err) noexcept {
  uint64_t next{};
  if(!checked_add(value,count,next))return fail(err,errc::overflow,0,"RS SPR session descent counter overflows");
  value=next;return true;
}
bool difference(uint64_t& total,uint64_t value,uint64_t previous,error& err) noexcept {
  if(value<previous)return fail(err,errc::invalid_graph,0,"RS SPR session descent inner counter regressed");
  return accumulate(total,value-previous,err);
}
error stopped_error(rs_spr_descent_stop reason,uint64_t at) noexcept {
  return {errc::resource_limit,at,reason==rs_spr_descent_stop::cancelled
    ? "RS SPR session descent cancelled with a verified carrier"
    : reason==rs_spr_descent_stop::sweep_limit
      ? "RS SPR session descent sweep limit reached with a verified carrier"
      : "RS SPR session descent work limit reached with a verified carrier"};
}
}

load_options rs_spr_descent_session::state::output_options() const noexcept {
  load_options output{};
  output.memory=progress.descent.retained_budget==1 ? &alternate : &primary;
  output.storage=storage;output.force_hash_collisions=force_hash_collisions;
  output.max_nodes=max_nodes;output.max_edges=max_edges;
  return output;
}
bool rs_spr_descent_session::state::synchronize(const rs_spr_session_metrics& observed,error& err) noexcept {
  auto& total=progress.descent;const auto& value=observed.sweep;
  if(!difference(total.work,value.work,accounted.work,err)||
     !difference(total.sweep_work,value.work,accounted.work,err)||
     !difference(total.prepare_work,value.prepare_work,accounted.prepare_work,err)||
     !difference(total.seed_work,value.seed_work,accounted.seed_work,err)||
     !difference(total.cuts_completed,value.cuts_completed,accounted.cuts_completed,err)||
     !difference(total.moves_scored,value.moves_scored,accounted.moves_scored,err)||
     !difference(total.target_class_cells,value.target_class_cells,accounted.target_class_cells,err)||
     !difference(total.frozen_node_class_cells,value.frozen_node_class_cells,accounted.frozen_node_class_cells,err)||
     !difference(total.patched_node_class_cells,value.patched_node_class_cells,accounted.patched_node_class_cells,err)||
     !difference(total.reuse_plan_work,value.reuse_plan_work,accounted.reuse_plan_work,err)||
     !difference(total.reuse_work,value.reuse_work,accounted.reuse_work,err)||
     !difference(total.reuse_copy_bytes,value.reuse_copy_bytes,accounted.reuse_copy_bytes,err)||
     !difference(progress.completed_batches,observed.completed_batches,accounted_batches,err))return false;
  if(total.work>limits.sweep.work.max_work)
    return fail(err,errc::overflow,total.work,"RS SPR session descent cumulative work exceeds its cap");
  accounted=value;accounted_batches=observed.completed_batches;
  progress.active=observed;progress.active_sweep=true;
  total.last_sweep=value;total.prepared=total.prepared||value.prepared;
  total.cancelled=total.cancelled||value.cancelled;
  return true;
}
void rs_spr_descent_session::state::stop(rs_spr_descent_stop reason,error cause,bool cancelled) noexcept {
  auto& total=progress.descent;
  inner.reset();progress.active_sweep=false;progress.active={};accounted={};accounted_batches=0;
  progress.phase=rs_spr_descent_session_phase::stopped;
  total.status=rs_status::incomplete;total.outcome=rs_spr_descent_outcome::retained_incomplete;
  total.stop=reason;total.stop_error=cause;total.cancelled=total.cancelled||cancelled;
  total.completed=total.plateau=total.no_eligible=false;
}
void rs_spr_descent_session::state::invalid(error cause) noexcept {
  inner.reset();progress.active_sweep=false;progress.active={};accounted={};accounted_batches=0;
  progress.phase=rs_spr_descent_session_phase::stopped;
  auto& total=progress.descent;
  total.status=cause.code==errc::resource_limit?rs_status::incomplete:
    cause.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
  total.outcome=rs_spr_descent_outcome::unavailable;
  total.stop=cause.code==errc::resource_limit
    ?(total.cancelled?rs_spr_descent_stop::cancelled:rs_spr_descent_stop::resource_limit)
    :rs_spr_descent_stop::invalid;
  total.stop_error=cause;total.retained=total.completed=total.plateau=total.no_eligible=false;
  total.score=total.ua_score=0;
}
bool rs_spr_descent_session::state::start_sweep(ogi::stop_token cancellation,error& err) noexcept {
  auto& total=progress.descent;
  if(cancellation.stop_requested()) {
    err=stopped_error(rs_spr_descent_stop::cancelled,total.sweeps_attempted);
    if(total.seed_verified){stop(rs_spr_descent_stop::cancelled,err,true);err={};return true;}
    return false;
  }
  if(total.sweeps_attempted==limits.max_sweeps) {
    err=stopped_error(rs_spr_descent_stop::sweep_limit,total.sweeps_attempted);
    if(total.seed_verified){stop(rs_spr_descent_stop::sweep_limit,err,false);err={};return true;}
    return false;
  }
  if(total.work>=limits.sweep.work.max_work) {
    err=stopped_error(rs_spr_descent_stop::resource_limit,total.work);
    if(total.seed_verified){stop(rs_spr_descent_stop::resource_limit,err,false);err={};return true;}
    return false;
  }
  if(!accumulate(total.work,1,err)||!accumulate(total.controller_work,1,err)||
     !accumulate(total.sweeps_attempted,1,err)){invalid(err);return false;}
  auto sweep=limits.sweep;sweep.work.max_work=limits.sweep.work.max_work-total.work;sweep.cancellation=cancellation;
  accounted={};accounted_batches=0;rs_spr_session_metrics observed{};
  const bool begun=inner.begin(current,query,sweep,observed,err);
  if(!synchronize(observed,err)){invalid(err);return false;}
  if(observed.sweep.seed_verified) {
    if(!total.seed_verified) {
      total.seed_verified=total.retained=total.retained_is_seed=true;
      total.seed_score=total.score=observed.sweep.seed_score;
      total.seed_ua_score=total.ua_score=observed.sweep.seed_ua_score;
    }else if(observed.sweep.seed_score!=total.score||observed.sweep.seed_ua_score!=total.ua_score) {
      fail(err,errc::invalid_graph,total.sweeps_attempted,"RS SPR session descent seed/current totals disagree");
      invalid(err);return false;
    }
  }
  if(!begun) {
    if(err.code==errc::resource_limit&&total.seed_verified) {
      const bool cancelled=observed.sweep.cancelled||cancellation.stop_requested();
      stop(cancelled?rs_spr_descent_stop::cancelled:rs_spr_descent_stop::resource_limit,err,cancelled);err={};return true;
    }
    invalid(err);return false;
  }
  if(observed.phase==rs_spr_session_phase::stopped) {
    const bool cancelled=observed.stop==rs_spr_session_stop::cancelled;
    stop(cancelled?rs_spr_descent_stop::cancelled:rs_spr_descent_stop::resource_limit,observed.stop_error,cancelled);
    err={};return true;
  }
  if(!total.seed_verified||(observed.phase!=rs_spr_session_phase::paused&&observed.phase!=rs_spr_session_phase::scanned)) {
    fail(err,errc::invalid_graph,total.sweeps_attempted,"RS SPR session descent begin did not establish a verified active sweep");
    invalid(err);return false;
  }
  progress.phase=rs_spr_descent_session_phase::paused;total.status=rs_status::incomplete;
  total.outcome=rs_spr_descent_outcome::retained_incomplete;total.stop=rs_spr_descent_stop::none;total.stop_error={};
  return true;
}
bool rs_spr_descent_session::state::complete_sweep(ogi::stop_token cancellation,error& err) noexcept {
  auto& total=progress.descent;
  if(!progress.active_sweep||progress.active.phase!=rs_spr_session_phase::scanned) {
    fail(err,errc::invalid_graph,total.sweeps_attempted,"RS SPR session descent finish needs a scanned inner sweep");
    invalid(err);return false;
  }
  const auto next_role=total.retained_budget==1 ? uint64_t{2} : uint64_t{1};
  const auto output=output_options();rs_fold next{};rs_spr_session_metrics observed{};
  const bool finished=inner.finish(next,output,observed,err,cancellation);
  if(!synchronize(observed,err)){invalid(err);return false;}
  if(!finished) {
    if(err.code==errc::resource_limit) {
      const bool cancelled=observed.sweep.cancelled||cancellation.stop_requested();
      stop(cancelled?rs_spr_descent_stop::cancelled:rs_spr_descent_stop::resource_limit,err,cancelled);err={};return true;
    }
    invalid(err);return false;
  }
  const auto step=observed.sweep;
  if(!step.completed||!step.verified) {
    const bool cancelled=observed.stop==rs_spr_session_stop::cancelled;
    stop(cancelled?rs_spr_descent_stop::cancelled:rs_spr_descent_stop::resource_limit,observed.stop_error,cancelled);
    err={};return true;
  }
  if(!next.usable()||!step.seed_verified||step.seed_score!=total.score||step.seed_ua_score!=total.ua_score||
     step.score>total.score||step.improved!=(step.score<total.score)||
     (!step.improved&&(step.ua_score!=total.ua_score||step.plateau==step.no_eligible))) {
    fail(err,errc::invalid_graph,total.sweeps_attempted,"RS SPR session descent verified winner/current contract disagrees");
    invalid(err);return false;
  }
  if(!accumulate(total.sweeps_completed,1,err)||
     (step.improved&&!accumulate(total.improvements,1,err))){invalid(err);return false;}
  // Both numerical caches and the old inner source pin die BEFORE replacing
  // current or preparing another sweep. Only the freshly verified result can
  // become an incumbent; no provisional exhaustive rank is ever promoted.
  inner.reset();progress.active_sweep=false;progress.active={};accounted={};accounted_batches=0;
  if(step.improved) {
    auto* displaced=current.storage_;current.storage_=next.storage_;next.storage_=nullptr;
    rs_fold::release_backing(displaced);
    total.retained_budget=next_role;total.score=step.score;total.ua_score=step.ua_score;total.retained_is_seed=false;
  }
  if(cancellation.stop_requested()) {
    const auto cause=stopped_error(rs_spr_descent_stop::cancelled,total.sweeps_attempted);
    stop(rs_spr_descent_stop::cancelled,cause,true);err={};return true;
  }
  if(!step.improved) {
    progress.phase=rs_spr_descent_session_phase::complete;total.status=rs_status::complete;
    total.outcome=step.no_eligible?rs_spr_descent_outcome::no_eligible:rs_spr_descent_outcome::plateau;
    total.completed=true;total.plateau=step.plateau;total.no_eligible=step.no_eligible;total.stop=rs_spr_descent_stop::none;
    return true;
  }
  if(total.sweeps_attempted==limits.max_sweeps) {
    stop(rs_spr_descent_stop::sweep_limit,stopped_error(rs_spr_descent_stop::sweep_limit,total.sweeps_attempted),false);
    return true;
  }
  progress.phase=rs_spr_descent_session_phase::paused;return true;
}

rs_spr_descent_session::~rs_spr_descent_session(){reset();}
void rs_spr_descent_session::reset() noexcept {
  if(state_){state_->~state();memory_->deallocate(state_);state_=nullptr;}
  memory_=nullptr;
}
bool rs_spr_descent_session::inspect(rs_spr_descent_session_metrics& report,error& err) const noexcept {
  if(!state_)return fail(err,errc::invalid_graph,0,"RS SPR descent session is unavailable");
  report=state_->progress;return true;
}
bool rs_spr_descent_session::begin(const rs_fold& source,const load_options& primary,memory_budget& alternate,
    memory_budget& query,rs_spr_descent_limits limits,rs_spr_descent_session_metrics& report,error& err) noexcept {
  report={};
  if(state_)return fail(err,errc::invalid_graph,0,"RS SPR descent session initialized twice");
  if(!source.usable()||source.metrics().root_union)
    return fail(err,errc::unsupported,0,"RS SPR descent session needs a ready fixed binary carrier");
  const auto* observation=source.storage_->observation_owner_->memory_;
  if(!primary.memory||primary.memory==&alternate||primary.memory==&query||&alternate==&query||
     primary.memory==source.storage_->memory_||&alternate==source.storage_->memory_||&query==source.storage_->memory_||
     primary.memory==observation||&alternate==observation||&query==observation)
    return fail(err,errc::invalid_graph,0,"RS SPR descent session needs private persistent primary/alternate/query budgets");
  if(primary.root_boundary.storage||primary.root_boundary.genome.id||primary.root_boundary.genome.count)
    return fail(err,errc::unsupported,0,"RS SPR descent session keeps ordinary reference UA");
  if(!limits.max_sweeps||!limits.sweep.reuse_inside||!limits.sweep.cut_batch||limits.sweep.cut_batch>64||!limits.sweep.tile_classes)
    return fail(err,errc::invalid_graph,0,"RS SPR descent session needs positive sweeps/tiles and reuse batch1..64");
  if(limits.sweep.cancellation.stop_requested())return fail(err,errc::resource_limit,0,"RS SPR descent session begin cancelled");
  if(!limits.sweep.work.max_work)return fail(err,errc::resource_limit,0,"RS SPR descent session initial admission exceeds work cap");
  auto* allocation=query.allocate(sizeof(state),err);if(!allocation)return false;
  memory_=&query;state_=::new(allocation) state{*primary.memory,alternate,query};auto& s=*state_;
  s.storage=primary.storage;s.force_hash_collisions=primary.force_hash_collisions;
  s.max_nodes=primary.max_nodes;s.max_edges=primary.max_edges;s.limits=limits;s.limits.sweep.cancellation={};
  auto& total=s.progress.descent;total.nodes=source.node_count();total.classes=source.observations().class_count();
  total.sites=source.observations().site_count();total.logical_leaves=source.observations().leaf_count();
  total.work=total.controller_work=1;
  const bool begun=s.current.share_from(source,err)&&s.start_sweep(limits.sweep.cancellation,err);
  report=s.progress;
  if(!begun||!total.seed_verified){reset();return false;}
  return true;
}
bool rs_spr_descent_session::advance(uint64_t max_batches,rs_spr_descent_session_metrics& report,error& err,
    ogi::stop_token cancellation) noexcept {
  return advance_impl(max_batches,report,err,cancellation,nullptr);
}
bool rs_spr_descent_session::advance_parallel(uint64_t max_batches,sampling_executor& executor,rs_spr_execution_limits limits,
    rs_spr_descent_session_metrics& report,rs_spr_execution_metrics& runtime,error& err,ogi::stop_token cancellation) noexcept {
  runtime={};runtime.attempted=true;runtime.workers_requested=limits.max_lanes;
  const auto started=clock_ns();
  struct elapsed {uint64_t start;uint64_t& out;~elapsed(){out=clock_ns()-start;}} timer{started,runtime.total_ns};
  if(!limits.max_lanes||limits.max_lanes>64||!limits.max_scratch_bytes)
    return fail(err,errc::invalid_graph,0,"invalid RS SPR execution limits");
  if(!state_||!max_batches||state_->progress.phase!=rs_spr_descent_session_phase::paused){
    runtime.completed=advance_impl(max_batches,report,err,cancellation,nullptr);return runtime.completed;
  }
  rs_spr_execution_detail::context call{executor,limits,runtime,state_->query};
  runtime.completed=advance_impl(max_batches,report,err,cancellation,&call);
  runtime.cancelled=runtime.cancelled||report.descent.cancelled;return runtime.completed;
}
bool rs_spr_descent_session::advance_impl(uint64_t max_batches,rs_spr_descent_session_metrics& report,error& err,
    ogi::stop_token cancellation,rs_spr_execution_detail::context* execution) noexcept {
  if(!state_)return fail(err,errc::invalid_graph,0,"RS SPR descent session is unavailable");
  auto& s=*state_;
  if(!max_batches||s.progress.phase==rs_spr_descent_session_phase::complete)return inspect(report,err);
  if(s.progress.phase!=rs_spr_descent_session_phase::paused)
    return fail(err,errc::invalid_graph,0,"RS SPR descent session is terminal, not resumable");
  if(!accumulate(s.progress.advances,1,err)){s.invalid(err);report=s.progress;return false;}
  uint64_t completed{};
  while(completed<max_batches) {
    if(!s.progress.active_sweep) {
      if(!s.start_sweep(cancellation,err)){report=s.progress;return false;}
      if(s.progress.phase!=rs_spr_descent_session_phase::paused){report=s.progress;return true;}
    }
    if(s.progress.active.phase==rs_spr_session_phase::paused) {
      const auto before=s.progress.completed_batches;rs_spr_session_metrics observed{};
      const bool advanced=s.inner.advance_impl(max_batches-completed,observed,err,cancellation,execution);
      if(!s.synchronize(observed,err)){s.invalid(err);report=s.progress;return false;}
      const auto added=s.progress.completed_batches-before;
      if(added>max_batches-completed||!accumulate(completed,added,err)) {
        if(err.code==errc::none)fail(err,errc::invalid_graph,added,"RS SPR descent session exceeded its batch quota");
        s.invalid(err);report=s.progress;return false;
      }
      if(!advanced){s.invalid(err);report=s.progress;return false;}
      if(observed.phase==rs_spr_session_phase::paused&&observed.sweep.moves_scored==observed.sweep.moves) {
        // Every positive cut contributes at least one planned move. Exhausted
        // moves leave only root/zero-target entries, whose old checked suffix
        // must finish before the final positive batch can yield or promote.
        const auto before_drain=s.progress.completed_batches;
        const bool drained=s.inner.advance_impl(1,observed,err,cancellation,execution);
        if(!s.synchronize(observed,err)){s.invalid(err);report=s.progress;return false;}
        if(s.progress.completed_batches!=before_drain) {
          fail(err,errc::invalid_graph,0,"RS SPR session descent exhausted moves gained a positive batch");
          s.invalid(err);report=s.progress;return false;
        }
        if(!drained){s.invalid(err);report=s.progress;return false;}
        if(observed.phase!=rs_spr_session_phase::scanned&&observed.phase!=rs_spr_session_phase::stopped) {
          fail(err,errc::invalid_graph,0,"RS SPR session descent exhausted moves left an unfinished suffix");
          s.invalid(err);report=s.progress;return false;
        }
      }
      if(observed.phase==rs_spr_session_phase::stopped) {
        const bool cancelled=observed.stop==rs_spr_session_stop::cancelled;
        s.stop(cancelled?rs_spr_descent_stop::cancelled:rs_spr_descent_stop::resource_limit,observed.stop_error,cancelled);
        err={};report=s.progress;return true;
      }
      if(!added&&observed.phase==rs_spr_session_phase::paused) {
        fail(err,errc::invalid_graph,0,"RS SPR descent session made no batch progress");
        s.invalid(err);report=s.progress;return false;
      }
    }
    if(s.progress.active.phase==rs_spr_session_phase::scanned) {
      if(!s.complete_sweep(cancellation,err)){report=s.progress;return false;}
    }
    if(s.progress.phase!=rs_spr_descent_session_phase::paused){report=s.progress;return true;}
  }
  report=s.progress;return true;
}
bool rs_spr_descent_session::finish(rs_fold& destination,rs_spr_descent_session_metrics& report,error& err,
    ogi::stop_token cancellation) noexcept {
  if(!state_)return fail(err,errc::invalid_graph,0,"RS SPR descent session is unavailable");
  auto& s=*state_;auto& total=s.progress.descent;
  if(destination.attempted_||s.progress.phase==rs_spr_descent_session_phase::finished||
     total.stop==rs_spr_descent_stop::invalid||!total.seed_verified||!total.retained||!s.current.usable())
    return fail(err,errc::invalid_graph,0,"RS SPR descent session or output cannot be finished");
  if(s.progress.phase==rs_spr_descent_session_phase::paused) {
    if(cancellation.stop_requested())s.stop(rs_spr_descent_stop::cancelled,
      stopped_error(rs_spr_descent_stop::cancelled,total.sweeps_attempted),true);
    else s.stop(rs_spr_descent_stop::none,{},false);
  }
  rs_fold staged{};
  if(!staged.share_from(s.current,err)){s.invalid(err);report=s.progress;return false;}
  s.inner.reset();s.progress.active_sweep=false;s.progress.active={};
  destination.attempted_=true;destination.storage_=staged.storage_;staged.storage_=nullptr;
  auto* retired=s.current.storage_;s.current.storage_=nullptr;rs_fold::release_backing(retired);
  s.progress.phase=rs_spr_descent_session_phase::finished;report=s.progress;err={};return true;
}
}
