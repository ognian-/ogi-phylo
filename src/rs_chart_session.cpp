#include "rs_chart_session_internal.hpp"
#include "rs_fold_internal.hpp"
#include "rs_envelope_internal.hpp"
#include "rs_chart_execution_internal.hpp"

namespace ogi_phylo {
rs_chart_session::state::~state(){retire_domain();}
void rs_chart_session::state::retire_domain() noexcept {
  rs_chart_session_detail::destroy(engine);
  for(auto* source:sources){source->~rs_fold();domain.deallocate(source);}
  sources=buffer<rs_fold*>{domain,true};aliases=buffer<uint64_t>{domain,true};
  qualified=buffer<const rs_fold*>{domain,true};
  rs_chart_builder_detail::release(compiled);
}
bool rs_chart_session::state::synchronize(error& err) noexcept {
  if(!checked_add(progress.admission_work,progress.search.work,progress.work)||progress.work>limits.family.kernel.work.max_work)
    return fail(err,errc::overflow,progress.work,"RS chart session cumulative work exceeds its frozen cap");
  const auto& search=progress.search;
  if(search.outcome==rs_scaffold_outcome::unavailable){progress.phase=rs_chart_session_phase::stopped;progress.next_depth=progress.next_ordinal=0;return false;}
  if(search.completed){progress.phase=rs_chart_session_phase::complete;progress.next_depth=progress.next_ordinal=0;return true;}
  if(search.stop!=rs_chart_optimize_stop::none){progress.phase=rs_chart_session_phase::stopped;progress.next_depth=progress.next_ordinal=0;return true;}
  progress.phase=rs_chart_session_phase::paused;
  return engine&&rs_chart_session_detail::position(*engine,progress.next_depth,progress.next_ordinal,err);
}
rs_chart_session::rs_chart_session() noexcept=default;
rs_chart_session::~rs_chart_session(){reset();}
void rs_chart_session::reset() noexcept {
  if(state_){state_->~state();memory_->deallocate(state_);state_=nullptr;}
  memory_=nullptr;
}
bool rs_chart_session::inspect(rs_chart_session_metrics& report,error& err) const noexcept {
  if(!state_)return fail(err,errc::invalid_graph,0,"RS chart session is unavailable");
  report=state_->progress;return true;
}
bool rs_chart_session::begin(const rs_fold& carrier,const rs_fold* const* donors,size_t count,rs_chart_band band,
    const load_options& primary,memory_budget& alternate,memory_budget& domain,memory_budget& query,
    rs_chart_session_limits limits,rs_chart_session_metrics& report,error& err) noexcept {
  return begin_impl(carrier,donors,count,band,primary,alternate,domain,query,limits,report,err,nullptr);
}
bool rs_chart_session::begin_parallel(const rs_fold& carrier,const rs_fold* const* donors,size_t count,rs_chart_band band,
    const load_options& primary,memory_budget& alternate,memory_budget& domain,memory_budget& query,
    rs_chart_session_limits limits,sampling_executor& executor,rs_chart_execution_limits execution,
    rs_chart_session_metrics& report,rs_chart_execution_metrics& runtime,error& err) noexcept {
  runtime={};runtime.attempted=true;report={};const auto start=clock_ns();
  if(!execution.max_lanes||execution.max_lanes>64||!execution.max_scratch_bytes)
    return fail(err,errc::invalid_graph,0,"invalid RS chart execution limits");
  bool ready{};
  {
    rs_chart_execution_detail::context call{executor,execution,runtime,query};
    ready=begin_impl(carrier,donors,count,band,primary,alternate,domain,query,limits,report,err,&call);
  }
  runtime.completed=ready;runtime.total_ns=clock_ns()-start;return ready;
}
bool rs_chart_session::begin_impl(const rs_fold& carrier,const rs_fold* const* donors,size_t count,rs_chart_band band,
    const load_options& primary,memory_budget& alternate,memory_budget& domain,memory_budget& query,
    rs_chart_session_limits limits,rs_chart_session_metrics& report,error& err,rs_chart_execution_detail::context* execution,
    rs_chart_builder_detail::version* compiled,uint64_t* projection_work,uint64_t* projection_copy_bytes) noexcept {
  report={};
  if(state_)return fail(err,errc::invalid_graph,0,"RS chart session initialized twice");
  if(!primary.memory||primary.memory==&alternate||primary.memory==&domain||primary.memory==&query||
     &alternate==&domain||&alternate==&query||&domain==&query)
    return fail(err,errc::invalid_graph,0,"RS chart session needs four private persistent budgets");
  if(primary.root_boundary.storage||primary.root_boundary.genome.id||primary.root_boundary.genome.count)
    return fail(err,errc::unsupported,0,"RS chart session keeps ordinary reference UA");
  if(!band.min_leaves||band.min_leaves>band.max_leaves)
    return fail(err,errc::malformed,0,"RS chart session band must be positive and ordered");
  if(count>64||count>limits.family.max_sources||(count&&!donors))
    return fail(err,count&&!donors?errc::invalid_graph:errc::resource_limit,count,"RS chart session donor roster is unavailable or over limit");
  const auto guard=[&](const rs_fold& source) noexcept {
    if(!source.fixed_storage())return fail(err,errc::unsupported,0,"RS chart session requires ready fixed sources");
    const auto* backing=source.storage_->memory_;const auto* observation=source.storage_->observation_owner_->memory_;
    if(primary.memory==backing||&alternate==backing||&domain==backing||&query==backing||
       primary.memory==observation||&alternate==observation||&domain==observation||&query==observation)
      return fail(err,errc::invalid_graph,0,"RS chart session budget aliases a source backing");
    return true;
  };
  if(!guard(carrier))return false;
  for(size_t i=0;i<count;++i)if(!donors[i]||!guard(*donors[i])){
    if(!donors[i])fail(err,errc::invalid_graph,i,"RS chart session donor is null");
    return false;
  }
  auto* allocation=domain.allocate(sizeof(state),err);if(!allocation)return false;
  memory_=&domain;state_=::new(allocation) state{*primary.memory,alternate,domain,query};auto& s=*state_;
  if(!rs_chart_builder_detail::retain(compiled)){
    reset();return fail(err,errc::resource_limit,0,"RS chart version reference limit reached");
  }
  s.compiled=compiled;
  s.output={primary.storage,primary.force_hash_collisions,primary.max_nodes,primary.max_edges};s.band=band;
  s.limits=limits;s.limits.family.kernel.cancellation={};
  bool cancelled{};
  rs_envelope_limits snapshot_limits{.work=limits.family.kernel.work,.cancellation=limits.family.kernel.cancellation,.retain_rows=false};
  rs_envelope_detail::meter admission{snapshot_limits,s.progress.admission_work,cancelled,err};
  const bool admitted=[&]() noexcept {
    if(!admission.take()||!s.sources.reserve(count+1,err)||!s.aliases.resize(count+1,err)||!s.qualified.resize(count+1,err))return false;
    for(size_t i=0;i<=count;++i){
      if(!admission.take(2))return false;
      auto* pin_memory=domain.allocate(sizeof(rs_fold),err);if(!pin_memory)return false;
      auto* pin=::new(pin_memory) rs_fold{};
      if(!s.sources.push(pin,err)){pin->~rs_fold();domain.deallocate(pin);return false;}
      if(!pin->share_from(i?*donors[i-1]:carrier,err))return false;
      domain.note_copy(sizeof(rs_fold*));uint64_t representative=i;
      for(size_t earlier=0;earlier<i;++earlier){
        if(!admission.take())return false;
        if(s.sources[earlier]->shares_backing(*pin)){representative=s.aliases[earlier];break;}
      }
      if(!admission.take())return false;
      s.aliases[i]=representative;s.qualified[i]=s.sources[size_t(representative)];
      domain.note_copy(sizeof(uint64_t)+sizeof(rs_fold*));
    }
    return admission.take(0);
  }();
  bool prepared=false;
  if(admitted){
    auto remaining=limits;remaining.family.kernel.work.max_work-=s.progress.admission_work;
    prepared=rs_chart_session_detail::create(s.engine,s.qualified.data(),s.qualified.size(),s.aliases.data(),band,s.output,
      s.primary,s.alternate,s.domain,s.query,remaining,s.progress.search,s.incumbent,s.progress.retained_budget,err,execution,
      compiled,projection_work,projection_copy_bytes);
  }
  if(!admitted||!prepared){
    if(s.progress.search.outcome==rs_scaffold_outcome::unavailable){
      s.progress.search.status=err.code==errc::resource_limit?rs_status::incomplete:
        err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
      s.progress.search.stop=cancelled||s.progress.search.cancelled?rs_chart_optimize_stop::cancelled:
        err.code==errc::resource_limit?rs_chart_optimize_stop::resource_limit:rs_chart_optimize_stop::invalid;
      s.progress.search.stop_error=err;
    }
    (void)s.synchronize(err);report=s.progress;report.phase=rs_chart_session_phase::unavailable;reset();return false;
  }
  if(!s.synchronize(err)){report=s.progress;report.phase=rs_chart_session_phase::unavailable;reset();return false;}
  if(s.progress.phase!=rs_chart_session_phase::paused)s.retire_domain();
  report=s.progress;return true;
}
bool rs_chart_session::advance(uint64_t max_prefixes,rs_chart_session_metrics& report,error& err,ogi::stop_token cancellation) noexcept {
  return advance_impl(max_prefixes,report,err,cancellation,nullptr);
}
bool rs_chart_session::advance_parallel(uint64_t max_prefixes,sampling_executor& executor,rs_chart_execution_limits execution,
    rs_chart_session_metrics& report,rs_chart_execution_metrics& runtime,error& err,ogi::stop_token cancellation) noexcept {
  runtime={};runtime.attempted=true;const auto start=clock_ns();
  if(!execution.max_lanes||execution.max_lanes>64||!execution.max_scratch_bytes)
    return fail(err,errc::invalid_graph,0,"invalid RS chart execution limits");
  if(!state_||!max_prefixes||state_->progress.phase==rs_chart_session_phase::complete){
    const bool observed=advance_impl(max_prefixes,report,err,cancellation,nullptr);
    runtime.completed=observed;runtime.total_ns=clock_ns()-start;return observed;
  }
  bool advanced{};
  {
    rs_chart_execution_detail::context call{executor,execution,runtime,state_->query};
    advanced=advance_impl(max_prefixes,report,err,cancellation,&call);
  }
  runtime.completed=advanced;runtime.total_ns=clock_ns()-start;return advanced;
}
bool rs_chart_session::advance_impl(uint64_t max_prefixes,rs_chart_session_metrics& report,error& err,
    ogi::stop_token cancellation,rs_chart_execution_detail::context* execution) noexcept {
  if(!state_)return fail(err,errc::invalid_graph,0,"RS chart session is unavailable");
  auto& s=*state_;
  if(!max_prefixes||s.progress.phase==rs_chart_session_phase::complete)return inspect(report,err);
  if(s.progress.phase!=rs_chart_session_phase::paused)return fail(err,errc::invalid_graph,0,"RS chart session is terminal, not resumable");
  if(!checked_add(s.progress.advances,1,s.progress.advances)){
    fail(err,errc::overflow,0,"RS chart session advance count overflows");
    s.progress.search.status=rs_status::invalid;s.progress.search.outcome=rs_scaffold_outcome::unavailable;
    s.progress.search.stop=rs_chart_optimize_stop::invalid;s.progress.search.stop_error=err;
    s.progress.phase=rs_chart_session_phase::stopped;s.retire_domain();report=s.progress;return false;
  }
  const bool advanced=rs_chart_session_detail::advance(*s.engine,max_prefixes,s.progress.prefixes_completed,err,cancellation,execution);
  const bool synchronized=s.synchronize(err);
  if(!advanced||!synchronized){
    s.progress.phase=rs_chart_session_phase::stopped;
    s.progress.search.outcome=rs_scaffold_outcome::unavailable;s.progress.search.stop=rs_chart_optimize_stop::invalid;
    s.progress.search.stop_error=err;s.progress.search.witness_verified=false;s.retire_domain();report=s.progress;return false;
  }
  if(s.progress.phase!=rs_chart_session_phase::paused)s.retire_domain();
  report=s.progress;return true;
}
bool rs_chart_session::finish(rs_fold& destination,rs_chart_session_metrics& report,error& err,ogi::stop_token cancellation) noexcept {
  if(!state_)return fail(err,errc::invalid_graph,0,"RS chart session is unavailable");
  auto& s=*state_;auto& search=s.progress.search;
  if(destination.attempted_||s.progress.phase==rs_chart_session_phase::finished||
     search.outcome==rs_scaffold_outcome::unavailable||!search.witness_verified||!s.incumbent.usable())
    return fail(err,errc::invalid_graph,0,"RS chart session or output cannot be finished");
  rs_fold staged{};
  if(!staged.share_from(s.incumbent,err)){
    search.status=rs_status::invalid;search.outcome=rs_scaffold_outcome::unavailable;search.stop=rs_chart_optimize_stop::invalid;
    search.stop_error=err;search.witness_verified=false;s.progress.phase=rs_chart_session_phase::stopped;
    s.retire_domain();report=s.progress;return false;
  }
  if(s.progress.phase==rs_chart_session_phase::paused&&cancellation.stop_requested()){
    search.cancelled=true;search.stop=rs_chart_optimize_stop::cancelled;
    search.stop_error={errc::resource_limit,search.work,"RS chart session finished after cancellation with a verified incumbent"};
  }
  s.retire_domain();destination.attempted_=true;destination.storage_=staged.storage_;staged.storage_=nullptr;
  auto* retired=s.incumbent.storage_;s.incumbent.storage_=nullptr;rs_fold::release_backing(retired);
  s.progress.phase=rs_chart_session_phase::finished;s.progress.next_depth=s.progress.next_ordinal=0;
  report=s.progress;err={};return true;
}
}
