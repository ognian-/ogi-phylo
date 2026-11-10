#include "rs_local_spr_search_internal.hpp"

namespace ogi_phylo {
namespace {
bool providers(rs_local_spr_session_budgets b,const load_options& output,error& err) noexcept {
  memory_budget* roles[]{b.observations,b.context,b.owner,b.scratch,b.control,output.memory};
  for(size_t i=0;i<6;++i){
    if(!roles[i])return fail(err,errc::invalid_graph,i,"RS local session needs six persistent providers");
    for(size_t j=0;j<i;++j)if(roles[i]==roles[j])
      return fail(err,errc::invalid_graph,i,"RS local session providers must be distinct");
  }
  return true;
}
}
rs_local_spr_session::~rs_local_spr_session(){reset();}
void rs_local_spr_session::reset() noexcept {
  if(data_){auto* old=data_;data_=nullptr;old->~state();memory_->deallocate(old);}memory_=nullptr;
}
bool rs_local_spr_session::inspect(rs_local_spr_session_metrics& out,error& err) const noexcept {
  err={};if(!data_)return fail(err,errc::invalid_graph,0,"RS local session is unavailable");
  out=data_->progress;out.search=data_->search.report;return true;
}
bool rs_local_spr_session::begin(const rs_local_spr& prepared,uint64_t seed,
    rs_local_spr_session_budgets budgets,const load_options& output,rs_local_spr_search_limits limits,
    rs_local_spr_session_metrics& out,error& err) noexcept {
  err={};
  if(data_)return fail(err,errc::invalid_graph,0,"RS local session initialized twice");
  if(!providers(budgets,output,err))return false;
  if(!prepared.usable()||!limits.starts||limits.starts>16||!limits.max_sweeps||limits.max_sweeps>64||
      limits.perturbations>64||limits.max_donors>16||!limits.local.workers||limits.local.workers>64||
      !limits.local.cut_batch||limits.local.cut_batch>8)
    return fail(err,errc::invalid_graph,0,"RS local session limits or preparation are invalid");
  auto* allocation=budgets.control->allocate(sizeof(state),err);if(!allocation)return false;
  auto* staged=::new(allocation) state{budgets,output};
  const bool built=[&]() noexcept {
    auto& progress=staged->progress;progress.limits=limits;progress.limits.local.kernel.cancellation={};
    if(!rs_local_spr_session_detail::access::detach(prepared,staged->source,staged->context,
         staged->prepared,budgets,output,limits,progress,err))return false;
    auto search_limits=limits;
    if(progress.setup_work>limits.local.kernel.work.max_work)
      return fail(err,errc::overflow,progress.setup_work,"RS local session setup exceeded WORK");
    search_limits.local.kernel.work.max_work-=progress.setup_work;
    (void)staged->search.begin(staged->prepared,seed,output,search_limits,staged->collection,err,nullptr,nullptr,true);
    if(!staged->search.ready){
      if(err.code==errc::none&&staged->search.report.stop_error.code!=errc::none)err=staged->search.report.stop_error;
      if(err.code==errc::none)fail(err,errc::invalid_graph,0,"RS local session initialization did not produce a resumable owner");
      return false;
    }
    staged->search.limits.local.kernel.cancellation={};
    progress.search=staged->search.report;progress.phase=rs_local_spr_session_phase::paused;return true;
  }();
  if(!built){out=staged->progress;out.search=staged->search.report;
    staged->~state();budgets.control->deallocate(staged);return false;}
  data_=staged;memory_=budgets.control;out=staged->progress;return true;
}
bool rs_local_spr_session::advance(uint64_t quota,rs_local_spr_session_metrics& out,error& err,
    ogi::stop_token cancellation) noexcept {
  err={};if(!data_)return fail(err,errc::invalid_graph,0,"RS local session is unavailable");
  auto& s=*data_;
  if(!quota||s.progress.phase==rs_local_spr_session_phase::complete)return inspect(out,err);
  if(s.progress.phase!=rs_local_spr_session_phase::paused)
    return fail(err,errc::invalid_graph,0,"RS local session is not resumable");
  if(cancellation.stop_requested())return fail(err,errc::resource_limit,0,"RS local session cancelled before admission");
  ++s.progress.advances;
  const auto outcome=s.search.advance(quota,err,cancellation);s.progress.search=s.search.report;
  if(s.search.terminal)s.progress.phase=outcome==rs_local_spr_outcome::unavailable?
    rs_local_spr_session_phase::invalid:rs_local_spr_session_phase::stopped;
  else if(s.search.next_start==s.search.limits.starts)s.progress.phase=rs_local_spr_session_phase::complete;
  out=s.progress;return outcome!=rs_local_spr_outcome::unavailable;
}
bool rs_local_spr_session::finish(rs_local_spr_collection& destination,rs_local_spr_session_metrics& out,
    error& err,ogi::stop_token cancellation) noexcept {
  err={};if(!data_)return fail(err,errc::invalid_graph,0,"RS local session is unavailable");
  auto& s=*data_;
  if(s.progress.phase!=rs_local_spr_session_phase::paused&&s.progress.phase!=rs_local_spr_session_phase::complete&&
     s.progress.phase!=rs_local_spr_session_phase::stopped)
    return fail(err,errc::invalid_graph,0,"RS local session has no verified result");
  if(cancellation.stop_requested())return fail(err,errc::resource_limit,0,"RS local session finish cancelled before admission");
  if(destination.attempted_)return fail(err,errc::invalid_graph,0,"RS local finish needs a fresh collection");
  if(s.finish_attempted)return fail(err,errc::invalid_graph,0,"RS local session finish is terminal after admission");
  s.finish_attempted=true;
  const auto failed=[&]() noexcept {
    if(err.code==errc::none)fail(err,errc::invalid_graph,0,"RS local session finish failed");
    s.search.report.cancelled|=cancellation.stop_requested();
    s.search.report.stop=s.search.report.cancelled?rs_local_spr_search_stop::cancelled:
      err.code==errc::resource_limit?rs_local_spr_search_stop::resource_limit:rs_local_spr_search_stop::invalid;
    s.search.report.stop_error=err;s.search.terminal=true;s.search.observe();
    if(err.code!=errc::resource_limit){s.search.report.retained=false;
      s.search.report.score=s.search.report.ua_score=0;s.search.report.outcome=rs_local_spr_outcome::unavailable;}
    s.progress.phase=err.code==errc::resource_limit?rs_local_spr_session_phase::stopped:rs_local_spr_session_phase::invalid;
    s.progress.search=s.search.report;out=s.progress;return false;
  };
  for(uint64_t ordinal=0;ordinal<=s.collection.donor_count();++ordinal){
    const rs_fold* point{};uint64_t total{},ua{};
    if(!ordinal){point=&s.source;total=s.search.report.seed_verification.score;ua=s.search.report.seed_verification.ua_score;}
    else{point=s.collection.donor_at(ordinal-1,err);
      if(!point||!rs_local_spr_session_detail::access::donor_totals(s.search,ordinal-1,total,ua,err))return failed();}
    rs_score_metrics verified{};const auto before=s.search.report.work;
    const bool scored=point->score({s.search.limits.local.kernel.work.max_work-before},verified,err,s.budgets.scratch);
    uint64_t next{};
    if(!checked_add(before,verified.work,next)||next>s.search.limits.local.kernel.work.max_work){
      fail(err,errc::overflow,before,"RS local finish verification exceeded WORK");return failed();}
    s.search.report.work=next;s.search.report.publication_work+=verified.work;
    if(!scored||cancellation.stop_requested()||verified.score!=total||verified.ua_score!=ua){
      if(err.code==errc::none){if(cancellation.stop_requested())fail(err,errc::resource_limit,next,"RS local session finish cancelled");
        else fail(err,errc::invalid_graph,ordinal,"RS local finish whole witness differs");}
      return failed();
    }
  }
  s.search.observe();
  if(!rs_local_spr_session_detail::access::collection_transfer(s.collection,destination,err))return failed();
  s.progress.search=s.search.report;s.progress.phase=rs_local_spr_session_phase::finished;
  out=s.progress;return true;
}
}
