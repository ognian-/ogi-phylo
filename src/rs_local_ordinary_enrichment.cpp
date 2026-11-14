#include <ogi_phylo/rs_local_ordinary_enrichment.hpp>
#include "rs_local_contributor_domain_internal.hpp"
#include "rs_local_ordinary_bridge_internal.hpp"
#include "rs_local_endpoint_stage_internal.hpp"
#include "radius_spr_internal.hpp"
#include <ogi/owned_object_array.hpp>

namespace ogi_phylo {
namespace {
namespace local=rs_local_contributor_detail;
using control=rs_conditional_chart_detail::configuration_access;
constexpr uint64_t terminal_cells=19;
uint64_t minimum(uint64_t a,uint64_t b) noexcept {return a<b?a:b;}
bool add(uint64_t& a,uint64_t b,error& err) noexcept {
  return checked_add(a,b,a)||fail(err,errc::overflow,a,"ordinary enrichment accounting overflows");
}
uint64_t cells(const radius_spr_report& p) noexcept {
  const auto& q=p.index;uint64_t result{};
  const uint64_t values[]{q.baseline_node_site_cells,q.baseline_edge_site_cells,q.node_site_cells,q.edge_site_cells};
  for(const auto n:values)
    if(!checked_add(result,n,result))return __UINT64_MAX__;
  return result;
}
bool valid(rs_local_enrichment_policy p) noexcept {
  return p.max_rounds&&p.max_objectives&&p.max_cells&&p.max_retained;
}
void narrow(rs_local_enrichment_policy& p,rs_local_enrichment_policy h) noexcept {
  p.max_rounds=minimum(p.max_rounds,h.max_rounds);p.max_objectives=minimum(p.max_objectives,h.max_objectives);
  p.max_cells=minimum(p.max_cells,h.max_cells);p.max_retained=minimum(p.max_retained,h.max_retained);
}
struct copy_scope {
  memory_budget* owners[8];uint64_t before[8]{};rs_local_enrichment_metrics& report;
  copy_scope(rs_local_domain_budgets b,rs_local_enrichment_metrics& r) noexcept
    :owners{b.controller,b.domain,b.observations,b.context,b.local_owner,b.scratch,b.primary,b.alternate},report{r}{
    for(unsigned i=0;i<8;++i)before[i]=owners[i]->tracked_copy_bytes();
  }
  ~copy_scope(){for(unsigned i=0;i<8;++i){const auto now=owners[i]->tracked_copy_bytes();
    const auto delta=now>=before[i]?now-before[i]:__UINT64_MAX__;
    if(!checked_add(report.copy_bytes,delta,report.copy_bytes))report.copy_bytes=__UINT64_MAX__;
  }}
};
struct rank {uint64_t score{},src{},dst{};bool improving{};};
bool better(const rank& a,const rank& b) noexcept {
  return a.score<b.score||(a.score==b.score&&(a.src<b.src||(a.src==b.src&&a.dst<b.dst)));
}
// Bounded lexical owned keys; no pending WORK view or whole donor survives.
struct collector {
  memory_budget& memory;local::ordinary_bridge& bridge;rs_local_enrichment_metrics& report;
  ogi::owned_object_array<local::endpoint> endpoints;
  buffer<rank> ranks;
  error allocation{};
  uint64_t neutral{},improving{},cell_room{};
  void* budget{};
  rs_context_limits (*remaining)(void*) noexcept{};
  bool (*absorb)(void*,uint64_t,uint64_t&,bool) noexcept{};
  collector(memory_budget& m,local::ordinary_bridge& b,rs_local_enrichment_metrics& r) noexcept
    :memory{m},bridge{b},report{r},ranks{m,true}{}
  static void* allocate(void* p,size_t n) noexcept {auto& s=*static_cast<collector*>(p);return s.memory.allocate(n,s.allocation);}
  static void release(void* p,void* value) noexcept {static_cast<collector*>(p)->memory.deallocate(value);}
  bool prepare(uint64_t n,uint64_t i,error& err) noexcept {
    uint64_t count{};if(!checked_add(n,i,count)||count>__SIZE_MAX__/sizeof(local::endpoint))
      return fail(err,errc::overflow,count,"ordinary enrichment endpoint quota overflows");
    neutral=n;improving=i;
    if(!endpoints.try_allocate(size_t(count),{this,allocate,release})){err=allocation;
      return err.code!=errc::none?false:fail(err,errc::resource_limit,count,"ordinary enrichment endpoint bank refused");}
    return ranks.reserve(size_t(count),err);
  }
  bool capture(const working_tree& tree,const spr_result& move,const radius_spr_candidate& candidate,
      const radius_spr_report& scan,error& err) noexcept {
    if(cells(scan)>cell_room)return fail(err,errc::resource_limit,cells(scan),"ordinary enrichment cumulative cell limit reached");
    if(candidate.score>scan.baseline_score)return true;
    const rank proposed{candidate.score,candidate.src,candidate.dst,candidate.score<scan.baseline_score};
    const auto quota=proposed.improving?improving:neutral;if(!quota)return true;
    uint64_t ranked{};bool rank_cancelled{};local::meter rank_work{remaining(budget),ranked,rank_cancelled,err};
    const bool rank_ready=rank_work.take(ranks.size()+1);
    if(!absorb(budget,ranked,report.control_work,rank_cancelled)||!rank_ready)return false;
    uint64_t count{},worst=local::none;
    for(size_t i=0;i<ranks.size();++i)if(ranks[i].improving==proposed.improving){
      ++count;if(worst==local::none||better(ranks[size_t(worst)],ranks[i]))worst=i;
    }
    if(count==quota&&!better(proposed,ranks[size_t(worst)]))return true;
    local::endpoint key{memory};local::ordinary_bridge_metrics measured{};
    const bool captured=bridge.capture(tree,move,key,remaining(budget),measured,err);
    if(!absorb(budget,measured.work,report.capture_work,measured.cancelled)||!captured)return false;
    for(size_t i=0;i<endpoints.size();++i){const auto& old=endpoints[i];
      if(old.words.size()!=key.words.size())continue;
      bool equal=true;uint64_t paid{};bool cancelled{};
      local::meter work{remaining(budget),paid,cancelled,err};
      for(size_t j=0;j<key.words.size();++j){if(!work.take()){equal=false;break;}
        if(old.words[j]!=key.words[j]){equal=false;break;}}
      if(!absorb(budget,paid,report.control_work,cancelled)||err.code!=errc::none)return false;
      if(equal){++report.duplicates;return true;}
    }
    uint64_t paid{};bool cancelled{};local::meter work{remaining(budget),paid,cancelled,err};
    const bool ready=work.take(5);if(!absorb(budget,paid,report.control_work,cancelled)||!ready)return false;
    local::endpoint* target{};
    if(count<quota){auto next=endpoints.try_emplace_back(memory);
      if(!next)return fail(err,errc::resource_limit,endpoints.size(),"ordinary enrichment endpoint slots exhausted");
      target=*next;if(!ranks.push(proposed,err))return false;
    }else {target=&endpoints[size_t(worst)];ranks[size_t(worst)]=proposed;}
    target->words=static_cast<buffer<uint64_t>&&>(key.words);
    target->members=static_cast<buffer<uint64_t>&&>(key.members);
    memory.note_copy(sizeof(rank)+2*sizeof(buffer<uint64_t>));
    return true;
  }
};
}

bool rs_local_domain::inspect_enrichment(rs_local_enrichment_summary& out,error& err) const noexcept {
  if(!data_)return fail(err,errc::invalid_graph,0,"ordinary enrichment owner is unavailable");
  out=data_->refinement.enrichment;return true;
}

bool rs_local_domain::enrich_ordinary_part(rs_local_query_basis expected,const graph& ordinary,uint64_t port,
    rs_local_enrichment_limits requested,rs_local_enrichment_metrics& report,error& err,ogi::stop_token caller) noexcept {
  report={};err={};
  if(!data_||!generation_)return fail(err,errc::invalid_graph,0,"ordinary enrichment needs a ready domain");
  auto& s=*data_;
  const auto expose=[&]() noexcept {rs_local_domain_access::refresh(s);report.domain=s.progress;
    report.summary=s.refinement.enrichment;};
  expose();
  if(expected.owner!=this||expected.generation!=generation_||expected.revision!=s.model.revision||!expected.revision){
    report.stale=true;return fail(err,errc::invalid_graph,expected.revision,"ordinary enrichment basis is stale");}
  if(s.prepared||!s.verification.completed||!s.carrier().usable())
    return fail(err,errc::invalid_graph,0,"ordinary enrichment needs a closed verified carrier");
  if(port>=2||s.model.ports.size()!=2||!valid(requested.cumulative)||!requested.radius||!requested.pair_cap||
     (!requested.neutral&&!requested.improving)||!requested.kernel.work.max_work||!requested.kernel.max_classes||
     !requested.kernel.tile_classes||requested.kernel.tile_classes>64||!requested.ordinary.tile_sites||
     requested.ordinary.trial_scoring!=fitch_trial_scoring::sparse)
    return fail(err,errc::invalid_graph,port,"ordinary enrichment needs two ports and explicit sparse bounded limits");
  memory_budget* roles[]{s.budgets.controller,s.budgets.domain,s.budgets.observations,s.budgets.context,
      s.budgets.local_owner,s.budgets.scratch,s.budgets.primary,s.budgets.alternate};
  for(auto* role:roles)
    if(role==ordinary.memory)return fail(err,errc::invalid_graph,0,"ordinary enrichment source aliases an owned domain role");
  if(s.budgets.context->current()||s.budgets.local_owner->current()||
     control::uses_budget(s.language,s.budgets.scratch)||control::uses_budget(s.language,s.budgets.context)||
     control::uses_budget(s.language,s.budgets.local_owner))
    return fail(err,errc::invalid_graph,0,"ordinary enrichment needs exclusive transient roles");
  auto policy=requested.cumulative;const auto old=s.refinement.enrichment;
  if(old.bound)narrow(policy,old.policy);
  const auto refuse=[&](rs_local_enrichment_stop stop,const char* why) noexcept {
    report.summary.stop=stop;return fail(err,errc::resource_limit,old.attempts,why);};
  if(old.attempts>=policy.max_rounds)return refuse(rs_local_enrichment_stop::round_limit,"ordinary enrichment round limit reached");
  if(old.ordinary_objectives>=policy.max_objectives||policy.max_objectives-old.ordinary_objectives<2)
    return refuse(rs_local_enrichment_stop::objective_limit,"ordinary enrichment objective limit reached");
  if(old.ordinary_cells>=policy.max_cells)return refuse(rs_local_enrichment_stop::work_limit,"ordinary enrichment cell limit reached");
  // Fixed-binary sparse edits have at most four removed/new edges. Reserve
  // diagnostic headroom for the baseline plus one query crossing the soft
  // cell boundary; no arithmetic wrap may erase a paid numerical prefix.
  uint64_t cell_tail{},cell_ceiling{};
  if(!checked_mul(requested.ordinary.max_node_site_work,32,cell_tail)||
     !checked_add(policy.max_cells,cell_tail,cell_ceiling))
    return refuse(rs_local_enrichment_stop::work_limit,"ordinary enrichment cell counters lack query-tail headroom");
  if(old.captured>=policy.max_retained)return refuse(rs_local_enrichment_stop::retention_limit,"ordinary enrichment retention limit reached");
  uint64_t quota{};
  if(!checked_add(requested.neutral,requested.improving,quota)||quota>policy.max_retained-old.captured)
    return fail(err,errc::invalid_graph,quota,"ordinary enrichment quotas exceed remaining cumulative retention");
  uint64_t context_room{};
  if(!checked_add(old.context_objectives,quota,context_room)||!checked_add(context_room,1,context_room))
    return refuse(rs_local_enrichment_stop::work_limit,"ordinary enrichment context counters lack terminal headroom");
  auto kernel=requested.kernel;
  kernel.work.max_work=minimum(600000000000ULL,minimum(kernel.work.max_work,
    minimum(s.model.limits.kernel.work.max_work,s.cursor.policy.search.local.kernel.work.max_work)));
  kernel.max_classes=minimum(kernel.max_classes,minimum(s.model.limits.kernel.max_classes,s.cursor.policy.search.local.kernel.max_classes));
  kernel.tile_classes=minimum(kernel.tile_classes,minimum(s.model.limits.kernel.tile_classes,s.cursor.policy.search.local.kernel.tile_classes));
  const auto entry=s.cursor.acquisition.spent;
  const auto operation=s.cursor.remaining(local::work_role::acquisition,kernel.work.max_work);
  if(operation<=terminal_cells||kernel.max_classes<s.model.classes)
    return refuse(rs_local_enrichment_stop::work_limit,"ordinary enrichment lacks full-pattern/control WORK");
  ogi::stop_source linked;const auto stop=[&]() noexcept {(void)linked.request_stop();};
  ogi::stop_callback requested_stop{requested.kernel.cancellation,stop},caller_stop{caller,stop};
  kernel.cancellation=linked.get_token();
  struct budget_binding {
    local::epoch& cursor;uint64_t entry,operation;rs_context_limits kernel;rs_local_enrichment_metrics& report;error& err;
    rs_context_limits remaining() noexcept {auto result=kernel;const auto used=cursor.acquisition.spent-entry;
      result.work.max_work=used<=operation&&terminal_cells<=operation-used?operation-used-terminal_cells:0;return result;}
    bool absorb(uint64_t work,uint64_t& phase,bool cancelled=false) noexcept {
      report.cancelled|=cancelled;const auto used=cursor.acquisition.spent-entry;
      if(used>operation||terminal_cells>operation-used||work>operation-used-terminal_cells)return fail(err,errc::overflow,work,"ordinary enrichment phase exceeded admitted WORK");
      return cursor.absorb(local::work_role::acquisition,work,err)&&add(phase,work,err);
    }
    bool take(uint64_t count) noexcept {uint64_t paid{};bool cancelled{};local::meter work{remaining(),paid,cancelled,err};
      const bool okay=work.take(count);return absorb(paid,report.control_work,cancelled)&&okay;}
  } budget{s.cursor,entry,operation,kernel,report,err};
  copy_scope copies{s.budgets,report};report.attempted=true;
  rs_local_enrichment_stop outcome=rs_local_enrichment_stop::invalid;
  uint64_t ordinary_objectives{};bool completed{};
  local::values staged{*s.budgets.domain};rs_conditional_chart_builder compiled;
  const bool done=[&]() noexcept {
    working_tree work;auto options=s.output;options.memory=s.budgets.local_owner;
    struct observe_topology {working_tree& tree;rs_local_enrichment_metrics& report;
      ~observe_topology(){report.topology=tree.metrics;}} topology{work,report};
    const auto cap=minimum(requested.pair_cap,policy.max_objectives-old.ordinary_objectives-1);
    uint64_t extra{};if(!checked_add(cap,1,extra))return fail(err,errc::overflow,cap,"ordinary enrichment trial plan overflows");
    if(!work.initialize(ordinary,options,err,{extra}))return false;
    local::ordinary_bridge bridge{*s.budgets.controller,*s.budgets.context,*s.budgets.scratch};
    local::ordinary_bridge_metrics prepared{};
    const bool prepared_ok=bridge.initialize(s.carrier(),s.model,port,ordinary,work,budget.remaining(),prepared,err);
    if(!add(report.context_objectives,prepared.context_identity_objectives,err)||
       !budget.absorb(prepared.work,report.bridge_work,prepared.cancelled)||!prepared_ok)return false;
    collector bank{*s.budgets.controller,bridge,report};bank.cell_room=policy.max_cells-old.ordinary_cells;
    bank.budget=&budget;bank.remaining=[](void* b) noexcept {return static_cast<budget_binding*>(b)->remaining();};
    bank.absorb=[](void* b,uint64_t n,uint64_t& p,bool c) noexcept {return static_cast<budget_binding*>(b)->absorb(n,p,c);};
    if(!budget.take(3)||!bank.prepare(requested.neutral,requested.improving,err))return false;
    buffer<radius_spr_candidate> candidates{*s.budgets.controller,true};
    if(cap>__SIZE_MAX__/sizeof(radius_spr_candidate))return fail(err,errc::resource_limit,cap,"ordinary enrichment candidate journal exceeds address space");
    if(!budget.take(cap)||!candidates.resize(size_t(cap),err))return false;
    radius_spr_job scan{};scan.working=&work;scan.memory=s.budgets.scratch;scan.options=s.output;scan.options.memory=scan.memory;
    scan.algorithm=requested.ordinary;scan.operation={requested.radius,cap,working_fitch_scoring::affected_ancestors};
    scan.candidates=candidates.data();scan.candidate_capacity=candidates.size();
    radius_spr_detail::part_capture capture{&bank,
      [](void* b,const radius_spr_detail::lateral_pair& p) noexcept {return static_cast<collector*>(b)->bridge.legal(p.src,p.dst);},
      [](void* b,const working_tree& w,const spr_result& m,const radius_spr_candidate& p,const radius_spr_report& r,error& e) noexcept {
        return static_cast<collector*>(b)->capture(w,m,p,r,e);}};
    const bool scanned=radius_spr_detail::run_scan(scan,linked.get_token(),&capture);
    report.ordinary=scan.report;report.cancelled|=scan.report.cancelled;
    ordinary_objectives=uint64_t(scan.report.index.serial_baseline_objective||scan.report.baseline_scored)+
      scan.report.index.sparse_trial_objectives;
    report.captured=bank.endpoints.size();
    // Pair-cap prefixes contain only complete, already rolled-back objectives.
    // Allocation/capture/cancellation failures never publish a partial union.
    if(!scanned&&!scan.report.incomplete){if(scan.problem.code!=errc::none||err.code==errc::none)err=scan.problem;
      if(err.code==errc::none)fail(err,errc::invalid_graph,0,"ordinary enrichment scan failed without a cause");
      return false;}
    if(cells(scan.report)>bank.cell_room)return fail(err,errc::resource_limit,cells(scan.report),"ordinary enrichment baseline crossed cumulative cell limit");
    if(!scanned)err={};
    outcome=scan.report.incomplete?(cap<requested.pair_cap?rs_local_enrichment_stop::objective_limit:
      rs_local_enrichment_stop::incomplete):rs_local_enrichment_stop::complete;
    local::metrics copied{};const bool copied_ok=local::copy(staged,s.model,budget.remaining(),copied,err);
    if(!budget.absorb(copied.work,report.staging_work,copied.cancelled)||!copied_ok)return false;
    for(size_t i=0;i<bank.endpoints.size();++i){
      auto& endpoint=bank.endpoints[i];local::ordinary_bridge_metrics scored{};
      const bool score_ok=bridge.score(endpoint,budget.remaining(),scored,err);
      if(!add(report.context_objectives,scored.conditional_objectives,err)||
         !budget.absorb(scored.work,report.context_work,scored.cancelled)||!score_ok)return false;
      if(endpoint.contextual_total!=bank.ranks[i].score||endpoint.contextual_total>scan.report.baseline_score)
        return fail(err,errc::invalid_graph,i,"ordinary nonworsening endpoint disagrees with its exact RS context");
      local::values merged{*s.budgets.domain};buffer<uint64_t> changed{*s.budgets.scratch,true};bool outside{};
      struct phase_binding {budget_binding& budget;rs_local_enrichment_metrics& report;} phase{budget,report};
      const local::endpoint_stage_control stage_control{&phase,
        [](void* p) noexcept {return static_cast<phase_binding*>(p)->budget.remaining();},
        [](void* p,uint64_t n,bool c) noexcept {auto& v=*static_cast<phase_binding*>(p);return v.budget.absorb(n,v.report.staging_work,c);},nullptr};
      local::endpoint_stage_metrics measured{};
      if(!local::stage_endpoint(staged,s.carrier(),bridge.cut(),endpoint,merged,*s.budgets.scratch,changed,outside,stage_control,measured,err))return false;
      if(outside)return fail(err,errc::invalid_graph,port,"ordinary enrichment endpoint changes the outside seam");
      for(auto changed_port:changed)if(changed_port!=port)
        return fail(err,errc::invalid_graph,changed_port,"ordinary enrichment changes another mandatory part");
      if(!changed.empty()){
        if(merged.contexts.size()<staged.contexts.size()||
           !add(report.new_contexts,merged.contexts.size()-staged.contexts.size(),err))return false;
        rs_local_domain_access::exchange_values(staged,merged);++report.admitted;
      }else ++report.duplicates;
    }
    if(report.admitted){rs_conditional_chart_update_metrics measured{};
      const bool built=control::initialize_local(compiled,s.carrier(),staged,*s.budgets.domain,*s.budgets.scratch,
        budget.remaining(),measured,err,&s.language);
      if(!budget.absorb(measured.update.work,report.compile_work,measured.update.cancelled)||!built)return false;
    }else if(outcome==rs_local_enrichment_stop::complete)outcome=rs_local_enrichment_stop::no_addition;
    uint64_t paid{};bool cancelled{};local::meter gate{budget.remaining(),paid,cancelled,err};
    const bool ready=gate.take(0);
    if(!budget.absorb(paid,report.control_work,cancelled)||!ready)return false;
    completed=true;return true;
  }();
  report.cancelled|=linked.stop_requested();
  const bool publish=done&&completed&&!report.cancelled;
  if(!publish){report.admitted=report.new_contexts=0;
    outcome=report.cancelled?rs_local_enrichment_stop::cancelled:
      (err.code==errc::resource_limit?rs_local_enrichment_stop::work_limit:rs_local_enrichment_stop::invalid);
    if(err.code==errc::none)fail(err,report.cancelled?errc::unsupported:errc::invalid_graph,0,
      report.cancelled?"ordinary enrichment cancelled before publication":"ordinary enrichment failed before publication");}
  // This reserved noncancellable terminal charge retains the exact paid prefix
  // even on failure. All arithmetic is checked before the no-fail publication.
  auto summary=old;summary.bound=true;summary.policy=policy;
  summary.last_port=port;summary.input_revision=expected.revision;
  summary.result_revision=publish&&report.admitted?staged.revision:s.model.revision;summary.stop=outcome;
  if(!s.cursor.absorb(local::work_role::acquisition,terminal_cells,err))return false;
  report.control_work+=terminal_cells;report.work=s.cursor.acquisition.spent-entry;
  const bool counted=add(summary.attempts,1,err)&&add(publish?summary.finished:summary.failures,1,err)&&
    add(summary.work,report.work,err)&&add(summary.ordinary_objectives,ordinary_objectives,err)&&
    add(summary.ordinary_cells,cells(report.ordinary),err)&&add(summary.context_objectives,report.context_objectives,err)&&
    add(summary.captured,report.captured,err)&&add(summary.admitted,report.admitted,err)&&add(summary.new_contexts,report.new_contexts,err);
  if(!counted)return false;
  if(publish&&report.admitted){
    rs_local_domain_access::exchange_values(s.model,staged);
    control::exchange(s.language,compiled);
  }
  s.refinement.enrichment=summary;s.budgets.controller->note_copy(sizeof(summary));
  // Retire the displaced/private model and compiled prefix before observing
  // post-call owner CURRENT. Teardown has no allocation or cancellation gate.
  compiled.reset();auto& staged_memory=staged.memory;
  staged.~values();::new(static_cast<void*>(&staged)) local::values{staged_memory};
  report.finished=publish;report.published=publish&&report.admitted;expose();
  return publish;
}
} // namespace ogi_phylo
