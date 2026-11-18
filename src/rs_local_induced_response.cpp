#include <ogi_phylo/rs_local_induced.hpp>
#include "rs_local_contributor_domain_internal.hpp"

namespace ogi_phylo {
namespace {
namespace local=rs_local_contributor_detail;
uint64_t minimum(uint64_t a,uint64_t b) noexcept{return a<b?a:b;}
bool add(uint64_t& total,uint64_t amount,error& err) noexcept {
  return checked_add(total,amount,total)||fail(err,errc::overflow,amount,"induced response accounting overflows");
}
template<class S> rs_context_limits bounded(const S& s,rs_context_limits kernel) noexcept {
  const auto& a=s.model.limits.kernel;const auto& b=s.cursor.policy.search.local.kernel;
  kernel.work.max_work=minimum(kernel.work.max_work,minimum(a.work.max_work,b.work.max_work));
  kernel.max_classes=minimum(kernel.max_classes,minimum(a.max_classes,b.max_classes));
  kernel.tile_classes=minimum(kernel.tile_classes,minimum(a.tile_classes,b.tile_classes));
  return kernel;
}
template<class S> struct operation {
  S& state;rs_context_limits kernel;uint64_t entry{},limit{};bool& cancelled;error& err;
  operation(S& s,rs_context_limits k,bool& c,error& e) noexcept
    :state{s},kernel{bounded(s,k)},entry{s.cursor.acquisition.spent},
     limit{s.cursor.remaining(local::work_role::acquisition,kernel.work.max_work)},cancelled{c},err{e}{
    const auto& session=s.cursor.session;
    if(session.initialized){
      const auto used=entry>=session.work_entry?entry-session.work_entry:__UINT64_MAX__;
      limit=minimum(limit,used<=session.progress.work_limit?session.progress.work_limit-used:0);
    }
  }
  rs_context_limits remaining() const noexcept {
    auto result=kernel;const auto used=state.cursor.acquisition.spent-entry;
    result.work.max_work=used<=limit?limit-used:0;return result;
  }
  bool absorb(uint64_t cost,uint64_t& phase,bool stopped=false) noexcept {
    cancelled|=stopped;
    if(cost>remaining().work.max_work)
      return fail(err,errc::overflow,cost,"induced response phase exceeds admitted WORK");
    return state.cursor.absorb(local::work_role::acquisition,cost,err)&&add(phase,cost,err);
  }
  bool take(uint64_t& phase,uint64_t count=1) noexcept {
    uint64_t used{};bool stopped{};local::meter meter{remaining(),used,stopped,err};
    const bool okay=meter.take(count);return absorb(used,phase,stopped)&&okay;
  }
};
struct copy_observer {
  memory_budget* roles[8]{};uint64_t before[8]{};
  template<class S> explicit copy_observer(S& s) noexcept {
    memory_budget* selected[]{s.budgets.controller,s.budgets.domain,s.budgets.observations,s.budgets.context,
      s.budgets.local_owner,s.budgets.scratch,s.budgets.primary,s.budgets.alternate};
    for(unsigned i=0;i<8;++i){roles[i]=selected[i];before[i]=roles[i]->tracked_copy_bytes();}
  }
  bool finish(uint64_t& total,error& err) const noexcept {
    for(unsigned i=0;i<8;++i){const auto now=roles[i]->tracked_copy_bytes();
      if(now<before[i])return fail(err,errc::overflow,i,"induced response copy observation wrapped");
      if(!add(total,now-before[i],err))return false;
    }
    return true;
  }
};
template<class O> bool parse(const char* text,size_t count,buffer<uint64_t>& members,
    memory_budget& memory,O& op,uint64_t& paid) noexcept {
  if(count&&!text)return fail(op.err,errc::malformed,0,"induced member CSV payload is absent");
  if(!op.take(paid,0))return false;
  uint64_t value{};bool digits{};
  for(size_t i=0;i<count;++i){
    if(!op.take(paid))return false;
    const auto c=static_cast<unsigned char>(text[i]);
    if(c>='0'&&c<='9'){
      if(!checked_mul(value,10,value)||!checked_add(value,uint64_t(c-'0'),value))
        return fail(op.err,errc::overflow,i,"induced member CSV rank overflows");
      digits=true;continue;
    }
    if(c!=','||!digits)return fail(op.err,errc::malformed,i,"induced member CSV needs decimal ranks separated by commas");
    if(!op.take(paid)||!members.push(value,op.err))return false;
    memory.note_copy(sizeof(uint64_t));value=0;digits=false;
  }
  if(count&&!digits)return fail(op.err,errc::malformed,count,"induced member CSV has a trailing comma");
  if(digits){
    if(!op.take(paid)||!members.push(value,op.err))return false;
    memory.note_copy(sizeof(uint64_t));
  }
  return true;
}
rs_status failed_status(const error& err,bool cancelled) noexcept {
  return cancelled||err.code==errc::resource_limit?rs_status::incomplete:
    err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
}
template<class S> bool run(S* state,const rs_local_domain* owner,uint64_t generation,
    rs_local_query_basis expected,const uint64_t* input,size_t count,const char* csv,size_t csv_size,bool from_csv,
    rs_induced_limits requested,rs_local_induced_metrics& report,error& err,ogi::stop_token caller,
    const rs_local_induced_observer* observer) noexcept {
  report={};err={};
  if(!state||!generation)return fail(err,errc::invalid_graph,0,"induced response needs a ready owner");
  auto& s=*state;rs_local_domain_access::refresh(s);report.domain=s.progress;report.status=rs_status::invalid;
  if(expected.owner!=owner||expected.generation!=generation||!expected.revision||expected.revision!=s.model.revision){
    report.stale=true;return fail(err,errc::invalid_graph,expected.revision,"induced response basis is stale");
  }
  report.input_generation=generation;report.input_revision=s.model.revision;
  const auto& kernel=requested.kernel;
  if(s.prepared||s.ordinary||!s.verification.completed||s.budgets.context->current()||s.budgets.local_owner->current()||
     !kernel.work.max_work||!kernel.max_classes||!kernel.tile_classes||kernel.tile_classes>64||
     !requested.max_nodes||!requested.max_edges||(observer&&!observer->inspect))
    return fail(err,errc::invalid_graph,0,"induced response needs closed ownership and explicit finite limits");
  const auto& retained=s.cursor.session;
  if(retained.initialized&&s.cursor.acquisition.spent<retained.work_entry)
    return fail(err,errc::invalid_graph,0,"induced response session WORK moved backwards");
  if(retained.initialized&&s.cursor.acquisition.spent-retained.work_entry>retained.progress.work_limit){
    report.status=rs_status::incomplete;
    return fail(err,errc::resource_limit,0,"induced response has no WORK within the retained session ceiling");
  }
  ogi::stop_source linked;const auto stop=[&]() noexcept{(void)linked.request_stop();};
  ogi::stop_callback a{caller,stop},b{requested.kernel.cancellation,stop};requested.kernel.cancellation=linked.get_token();
  operation op{s,requested.kernel,report.cancelled,err};copy_observer copies{s};report.attempted=true;
  report.effective=op.kernel;report.effective.work.max_work=op.limit;report.effective.cancellation={};report.work_limit=op.limit;
  bool okay{};
  {
    buffer<uint64_t> parsed{*s.budgets.controller,true};
    rs_induced_grammar grammar;buffer<rs_induced_row> rows{*s.budgets.local_owner};
    okay=!from_csv||parse(csv,csv_size,parsed,*s.budgets.controller,op,report.parse_work);
    if(from_csv){input=parsed.data();count=parsed.size();}
    report.members=count;
    if(okay&&!op.remaining().work.max_work)
      okay=fail(err,errc::resource_limit,report.work_limit,"induced restriction exhausted its admitted WORK");
    if(okay){
      requested.kernel=op.remaining();
      const bool built=grammar.initialize(s.language,input,count,{s.budgets.context,s.budgets.scratch},requested,report.restriction,err);
      okay=op.absorb(report.restriction.work,report.restriction_work,report.restriction.cancelled)&&built&&report.restriction.completed;
    }
    if(okay&&!op.remaining().work.max_work)
      okay=fail(err,errc::resource_limit,report.work_limit,"induced envelopes exhausted their admitted WORK");
    if(okay){
      const bool evaluated=grammar.envelopes(*s.budgets.scratch,*s.budgets.local_owner,op.remaining(),rows,report.response,err);
      okay=op.absorb(report.response.work,report.response_work,report.response.cancelled)&&evaluated&&report.response.completed;
    }
    if(okay&&observer){
      okay=op.take(report.observer_work);
      if(okay){
        okay=observer->inspect(observer->context,grammar,{rows.data(),rows.size()},err)&&err.code==errc::none;report.observed=okay;
        if(!okay&&err.code==errc::none)fail(err,errc::invalid_graph,0,"induced response observer rejected the completed rows");
      }
    }
    if(okay)okay=op.take(report.observer_work,0);
  }
  report.response.rows_retained=false;
  report.work=s.cursor.acquisition.spent-op.entry;
  if(!copies.finish(report.copy_bytes,err))okay=false;
  auto& session=s.cursor.session;
  if(session.initialized){
    session.progress.work=s.cursor.acquisition.spent-session.work_entry;
    if(session.progress.work>session.progress.work_limit){
      fail(err,errc::overflow,session.progress.work,"induced diagnostic exceeded its retained session WORK");okay=false;
    }
    if(!add(session.progress.copy_bytes,report.copy_bytes,err))okay=false;
  }
  report.cancelled|=linked.stop_requested();report.completed=okay&&!report.cancelled;
  report.lower_bound_available=report.completed;
  if(!report.completed){report.response.completed=false;report.response.inside_relaxation=report.response.reference_relaxation=0;}
  report.status=report.completed?rs_status::complete:failed_status(err,report.cancelled);
  rs_local_domain_access::refresh(s);report.domain=s.progress;return report.completed;
}
} // namespace
bool rs_local_domain::induced_response(rs_local_query_basis expected,const uint64_t* members,size_t count,
    rs_induced_limits limits,rs_local_induced_metrics& report,error& err,ogi::stop_token cancellation,
    const rs_local_induced_observer* observer) noexcept {
  return run(data_,this,generation_,expected,members,count,nullptr,0,false,limits,report,err,cancellation,observer);
}
bool rs_local_domain::induced_response_csv(rs_local_query_basis expected,const char* csv,size_t size,
    rs_induced_limits limits,rs_local_induced_metrics& report,error& err,ogi::stop_token cancellation,
    const rs_local_induced_observer* observer) noexcept {
  return run(data_,this,generation_,expected,nullptr,0,csv,size,true,limits,report,err,cancellation,observer);
}
} // namespace ogi_phylo
