#include "rs_local_contributor_stage.hpp"
#include "rs_local_contributor_staging.hpp"
#include "rs_local_refinement_search_internal.hpp"
#include "rs_local_prepared_internal.hpp"
#include "rs_local_experiment_internal.hpp"
#include "rs_local_spr_execution_internal.hpp"

namespace ogi_phylo::rs_local_refinement_detail {
bool observe_spr_metrics(rs_local_prepared_spr_metrics& out,const rs_local_prepared_spr_metrics& in,error& err) noexcept {
  if(!in.attempted){
    // An admitted hard stop may precede the next scan (including begin_call).
    // Withdraw resumability without replaying the preceding numeric totals.
    out.pending=out.yielded=false;return true;
  }
  const bool first=!out.attempted;out.attempted=true;
  if(first)out.scratch_entry_bytes=in.scratch_entry_bytes;
  out.scratch_return_bytes=in.scratch_return_bytes;
  out.neighborhood=in.neighborhood;out.next_cut=in.next_cut;out.neighborhood_cuts=in.neighborhood_cuts;
  out.pending=in.pending;out.yielded=in.yielded;
  if(in.scratch_peak_bytes>out.scratch_peak_bytes)out.scratch_peak_bytes=in.scratch_peak_bytes;
  const auto add=[&](uint64_t& value,uint64_t delta) noexcept {
    return checked_add(value,delta,value)||fail(err,errc::overflow,delta,"prepared SPR diagnostic total overflows");
  };
  return rs_local_spr_execution_detail::observe_batch(out.batch,in.batch,err)&&
    add(out.advances,in.advances)&&add(out.work,in.work)&&add(out.candidates_scored,in.candidates_scored)&&add(out.cuts_completed,in.cuts_completed)&&
    add(out.tiles,in.tiles)&&add(out.frozen_cells,in.frozen_cells)&&add(out.patched_cells,in.patched_cells)&&add(out.reused_rows,in.reused_rows);
}
}

namespace ogi_phylo::rs_local_prepared_detail {
namespace local=rs_local_contributor_detail;
namespace numerical=rs_local_refinement_detail;
struct state {
  memory_budget& memory;
  rs_local_query_basis basis{};
  uint64_t root{},cut{},entry_work{},whole_work{},publication_reserve{};
  uint64_t copies[8]{};
  bool preserve_language{};
  rs_local_prepared_limits policy{};
  rs_local_prepared_record record{};
  rs_local_prepared_metrics progress{};
  rs_context context;
  rs_local_endpoint_detail::context_profile profile;
  rs_local_spr problem;
  numerical::prepared_search* search{};
  explicit state(rs_local_domain_budgets b) noexcept:memory{*b.controller},profile{*b.context}{}
  ~state(){numerical::access::destroy_prepared(search);}
};
void destroy(state*& p) noexcept {
  if(!p)return;
  auto& memory=p->memory;p->~state();memory.deallocate(p);p=nullptr;
}
} // namespace ogi_phylo::rs_local_prepared_detail

namespace ogi_phylo {
namespace {
namespace local=rs_local_contributor_detail;
namespace prepared=rs_local_prepared_detail;
namespace numerical=rs_local_refinement_detail;
using control=rs_conditional_chart_detail::configuration_access;
uint64_t minimum(uint64_t a,uint64_t b) noexcept{return a<b?a:b;}
void clear_fold(rs_fold& fold) noexcept{fold.~rs_fold();::new(static_cast<void*>(&fold)) rs_fold{};}
template<class S> rs_context_limits remaining(const S& s,const prepared::state& p,rs_context_limits requested,uint64_t reserve) noexcept {
  auto k=p.policy.kernel;
  k.work.max_work=minimum(k.work.max_work,requested.work.max_work);
  k.max_classes=minimum(k.max_classes,requested.max_classes);k.tile_classes=minimum(k.tile_classes,requested.tile_classes);
  const auto spent=s.cursor.acquisition.spent-p.entry_work;
  const auto left=spent<=p.policy.kernel.work.max_work?p.policy.kernel.work.max_work-spent:0;
  k.work.max_work=minimum(k.work.max_work,s.cursor.remaining(local::work_role::acquisition,left));
  k.work.max_work=reserve<=k.work.max_work?k.work.max_work-reserve:0;k.cancellation=requested.cancellation;return k;
}
template<class S> bool absorb(S& s,uint64_t amount,uint64_t& phase,error& err) noexcept {
  return s.cursor.absorb(local::work_role::acquisition,amount,err)&&
    (checked_add(phase,amount,phase)||fail(err,errc::overflow,amount,"prepared phase WORK overflows"));
}
bool observe_numeric(prepared::state& p,const numerical::prepared_search_metrics& n,error& err) noexcept {
  auto& r=p.progress;
  for(unsigned i=0;i<8;++i)r.start[i]=n.start[i];
  r.starts_started=n.starts_started;r.starts_completed=n.starts_completed;r.active_start=n.active_start;
  r.candidates_scored=n.candidates_scored;r.seed_evaluations=n.seed_evaluations;
  r.accepted_nni=n.accepted_nni;r.accepted_spr=n.accepted_spr;r.retained=n.retained;
  r.spr_improving_prefixes=n.spr_improving_prefixes;
  r.next_spr=n.next_spr;r.completed=n.completed;r.cancelled|=n.cancelled;
  r.node_class_cells+=n.node_class_cells;r.edge_class_cells+=n.edge_class_cells;r.tiles+=n.tiles;
  return numerical::observe_spr_metrics(r.spr,n.spr,err);
}
template<class S> void expose(S& s,rs_local_prepared_metrics& out) noexcept {
  if(s.prepared){auto& p=*s.prepared;p.progress.work=s.cursor.acquisition.spent-p.entry_work;
    memory_budget* roles[]{s.budgets.controller,s.budgets.domain,s.budgets.observations,s.budgets.context,s.budgets.local_owner,s.budgets.scratch,s.budgets.primary,s.budgets.alternate};
    p.progress.copy_bytes=0;
    for(unsigned i=0;i<8;++i){const auto now=roles[i]->tracked_copy_bytes();
      if(now>=p.copies[i])p.progress.copy_bytes+=now-p.copies[i];}
    out=p.progress;
  }
  rs_local_domain_access::refresh(s);out.domain=s.progress;out.summary=s.refinement.prepared;
  const auto& bank=s.refinement.terminals;
  out.terminal_attempt=bank.attempt;out.terminal_part=bank.part;out.terminal_count=bank.count;
  for(unsigned i=0;i<8;++i)out.terminal[i]=bank.entries[i].provenance;
  out.open=bool(s.prepared);
}
template<class S> void close(S& s,rs_local_prepared_metrics& out,error& err,bool published,bool cancelled,bool discarded=false) noexcept {
  auto& p=*s.prepared;auto& r=p.record;auto& h=s.refinement.prepared;
  p.progress.spr.pending=p.progress.spr.yielded=false;
  const auto retirement=p.search?numerical::access::prepared_retirement_work(*p.search):0;
  if(retirement&&!s.cursor.absorb(local::work_role::acquisition,retirement,err))published=false;
  if(p.search)numerical::access::retire_prepared_terminals(*p.search);
  p.progress.control_work+=retirement;
  // Every entry/advance leaves these actual scalar publications admitted.
  if(!s.cursor.absorb(local::work_role::acquisition,prepared::terminal_cells,err))published=false;
  p.progress.control_work+=prepared::terminal_cells;
  r.result_revision=s.model.revision;r.after_work=s.cursor.acquisition.spent;r.work=r.after_work-r.before_work;
  cancelled=!published&&!discarded&&cancelled;
  r.after_total=s.verification.score;r.after_ua=s.verification.ua_score;r.published=published;r.cancelled=cancelled;r.discarded=discarded;
  r.error_code=published||discarded?errc::none:(err.code==errc::none?errc::resource_limit:err.code);
  r.starts_started=p.progress.starts_started;r.starts_completed=p.progress.starts_completed;
  r.candidates_scored=p.progress.candidates_scored;r.seed_evaluations=p.progress.seed_evaluations;
  r.accepted_nni=p.progress.accepted_nni;r.accepted_spr=p.progress.accepted_spr;r.retained=p.progress.retained;
  r.spr_improving_prefixes=p.progress.spr_improving_prefixes;
  if(!published){r.adopted=false;r.new_contexts=r.retired_ports=r.retired_contexts=0;}
  ++h.attempts;h.finished+=published;h.failures+=!published&&!discarded;h.discards+=discarded;h.adoptions+=r.adopted;h.work+=r.work;
  h.candidates_scored+=r.candidates_scored;h.seed_evaluations+=r.seed_evaluations;
  h.starts_started+=r.starts_started;h.starts_completed+=r.starts_completed;
  h.accepted_nni+=r.accepted_nni;h.accepted_spr+=r.accepted_spr;h.retained+=r.retained;h.last=r;
  h.spr_improving_prefixes+=r.spr_improving_prefixes;
  s.budgets.controller->note_copy(sizeof(h));
  expose(s,out);out.work=r.work;out.published=published;out.adopted=r.adopted;out.cancelled=cancelled;
  prepared::destroy(s.prepared);clear_fold(s.carriers[1-s.active]);expose(s,out);
}
template<class S> bool charge_numeric(S& s,prepared::state& p,const numerical::prepared_search_metrics& n,error& err) noexcept {
  const auto before=p.progress.candidates_scored+p.progress.seed_evaluations;
  uint64_t now{},acquired{},joint{};
  if(!checked_add(n.candidates_scored,n.seed_evaluations,now)||now<before||
      !checked_add(s.refinement.acquisition_trials,now-before,acquired)||
      !checked_add(acquired,s.refinement.summary.candidates_scored,joint)||
      !checked_add(joint,s.refinement.summary.seed_evaluations,joint)||joint>local::experiment_joint_ceiling(s.cursor.policy))
    return fail(err,errc::overflow,now,"prepared actual trials exceed the cumulative joint allowance");
  s.refinement.acquisition_trials=acquired;
  s.budgets.controller->note_copy(sizeof(uint64_t));
  const bool charged=absorb(s,n.work,p.progress.search_work,err);
  const bool observed=observe_numeric(p,n,err);return charged&&observed;
}
}

bool rs_local_domain::inspect_prepared_refinement(rs_local_prepared_metrics& out,error& err) const noexcept {
  out={};err={};if(!data_)return fail(err,errc::invalid_graph,0,"prepared inspection needs a current owner");
  expose(*data_,out);return true;
}
bool rs_local_domain::begin_prepared_refinement(rs_local_query_basis expected,uint64_t root,
    const rs_local_prepared_start* starts,size_t count,rs_local_prepared_limits requested,
    rs_local_prepared_metrics& report,error& err,ogi::stop_token cancellation) noexcept {
  return begin_prepared_refinement_selected(expected,root,starts,count,requested,report,err,cancellation,nullptr);
}
bool rs_local_domain::begin_prepared_refinement_selected(rs_local_query_basis expected,uint64_t root,
    const rs_local_prepared_start* starts,size_t count,rs_local_prepared_limits requested,
    rs_local_prepared_metrics& report,error& err,ogi::stop_token cancellation,
    const rs_context_detail::selected_context_view* selected) noexcept {
  report={};err={};if(!data_||!generation_)return fail(err,errc::invalid_graph,0,"prepared refinement needs a current owner");
  auto& s=*data_;expose(s,report);
  if(expected.owner!=this||expected.generation!=generation_||expected.revision!=s.model.revision){report.stale=true;return fail(err,errc::invalid_graph,0,"prepared basis is foreign or stale");}
  if(s.prepared||s.ordinary||!starts||!count||count>8||root>=s.model.ports.size()||!s.verification.completed||!s.refinement.trials_known||
      s.budgets.context->current()||s.budgets.local_owner->current())
    return fail(err,errc::invalid_graph,root,"prepared begin needs one exact part and empty private roles");
  if(control::uses_budget(s.language,s.budgets.local_owner)||control::uses_budget(s.language,s.budgets.scratch))
    return fail(err,errc::invalid_graph,0,"prepared private roles alias the immutable language");
  uint64_t initial_trials{};
  if(!checked_add(s.refinement.acquisition_trials,s.refinement.summary.candidates_scored,initial_trials)||
      !checked_add(initial_trials,s.refinement.summary.seed_evaluations,initial_trials))
    return fail(err,errc::overflow,0,"prepared initial joint trial history overflows");
  if(initial_trials>=local::experiment_joint_ceiling(s.cursor.policy))
    return fail(err,errc::resource_limit,initial_trials,"prepared begin has no admitted joint trial allowance");
  if(!requested.kernel.work.max_work||!requested.kernel.max_classes||!requested.kernel.tile_classes||requested.kernel.tile_classes>64||
      !requested.max_neighborhoods||requested.max_neighborhoods>512||requested.max_spr_escapes>128||!requested.retain||requested.retain>16||
      uint64_t(requested.spr_policy)>uint64_t(rs_local_prepared_spr_policy::first_improving_cut))
    return fail(err,errc::invalid_graph,0,"prepared policy requires explicit finite limits");
  const bool continued=s.cursor.policy.experiment==rs_locus_experiment_kind::continued_large;
  const auto close_reserve=prepared::terminal_cells+(continued?32:0);
  if(!continued&&requested.spr_policy!=rs_local_prepared_spr_policy::best_complete)
    return fail(err,errc::invalid_graph,0,"first improving cut requires the explicitly continued large profile");
  for(size_t i=0;i<count;++i){const auto& start=starts[i];
    if(start.kind==rs_local_refinement_seed_kind::prepared_terminal?
        (!continued||start.generator_seed||start.generator_depth||!start.terminal_attempt||
          start.terminal_attempt!=s.refinement.terminals.attempt||start.terminal_index>=s.refinement.terminals.count):
       (start.terminal_attempt||start.terminal_index||
       (start.kind==rs_local_refinement_seed_kind::current?(start.generator_seed||start.generator_depth):
       start.kind==rs_local_refinement_seed_kind::independent?bool(start.generator_depth):
       start.kind!=rs_local_refinement_seed_kind::perturbed||!start.generator_depth||start.generator_depth>64)))
      return fail(err,errc::invalid_graph,i,"prepared start declaration is invalid");
  }
  requested.kernel.work.max_work=minimum(requested.kernel.work.max_work,s.model.limits.kernel.work.max_work);
  requested.kernel.work.max_work=minimum(requested.kernel.work.max_work,s.cursor.policy.search.local.kernel.work.max_work);
  requested.kernel.max_classes=minimum(requested.kernel.max_classes,s.model.limits.kernel.max_classes);
  requested.kernel.max_classes=minimum(requested.kernel.max_classes,s.cursor.policy.search.local.kernel.max_classes);
  requested.kernel.tile_classes=minimum(requested.kernel.tile_classes,s.model.limits.kernel.tile_classes);
  requested.kernel.tile_classes=minimum(requested.kernel.tile_classes,s.cursor.policy.search.local.kernel.tile_classes);
  if(requested.kernel.max_classes<s.model.classes||requested.kernel.work.max_work<=close_reserve||
      s.cursor.remaining(local::work_role::acquisition,requested.kernel.work.max_work)<=close_reserve)
    return fail(err,errc::resource_limit,0,"prepared begin cannot admit complete accounting");
  auto* allocation=s.budgets.controller->allocate(sizeof(prepared::state),err);if(!allocation)return false;
  s.prepared=::new(allocation) prepared::state{s.budgets};auto& p=*s.prepared;
  p.basis=expected;p.root=root;p.policy=requested;p.policy.kernel.cancellation={};p.entry_work=s.cursor.acquisition.spent;
  p.preserve_language=selected!=nullptr;
  memory_budget* roles[]{s.budgets.controller,s.budgets.domain,s.budgets.observations,s.budgets.context,s.budgets.local_owner,s.budgets.scratch,s.budgets.primary,s.budgets.alternate};
  for(unsigned i=0;i<8;++i)p.copies[i]=roles[i]->tracked_copy_bytes();
  p.record={};p.record.ordinal=s.refinement.prepared.attempts+1;p.record.part=local::none;
  p.record.input_revision=p.record.result_revision=s.model.revision;p.record.before_work=p.entry_work;
  p.record.before_total=p.record.after_total=s.verification.score;p.record.before_ua=p.record.after_ua=s.verification.ua_score;
  p.record.starts=count;p.record.max_neighborhoods=requested.max_neighborhoods;p.record.max_spr_escapes=requested.max_spr_escapes;p.record.retain_limit=requested.retain;
  p.record.spr_policy=requested.spr_policy;
  for(size_t i=0;i<count;++i)p.record.declared[i]=starts[i];
  s.budgets.controller->note_copy(sizeof(p.record)+sizeof(p.policy)+sizeof(p.basis));
  p.progress.attempted=true;p.progress.starts=count;
  ogi::stop_source linked{};const auto stop=[&]() noexcept{(void)linked.request_stop();};
  ogi::stop_callback caller_stop{cancellation,stop},request_stop{requested.kernel.cancellation,stop};
  auto operation=requested.kernel;operation.cancellation=linked.get_token();
  const auto limits=[&](uint64_t reserve=local::none) noexcept{return remaining(s,p,operation,reserve==local::none?close_reserve:reserve);};
  const auto take=[&](uint64_t amount=1) noexcept {uint64_t work{};bool cancelled{};local::meter meter{limits(),work,cancelled,err};
    const bool ok=meter.take(amount);p.progress.cancelled|=cancelled;return absorb(s,work,p.progress.preparation_work,err)&&ok;};
  const bool done=[&]() noexcept {
    const bool scored=s.carrier().score({limits().work.max_work},p.progress.source,err,s.budgets.scratch);
    if(!absorb(s,p.progress.source.work,p.progress.verification_work,err)||!scored)return false;
    if(p.progress.source.score!=s.verification.score||p.progress.source.ua_score!=s.verification.ua_score)
      return fail(err,errc::invalid_graph,0,"prepared source fresh TOTAL/UA differs");
    p.whole_work=p.progress.source.work;uint64_t gates{};
    if(!checked_mul(p.whole_work,3,gates)||!checked_add(gates,close_reserve,gates))return fail(err,errc::overflow,0,"prepared verification reserve overflows");
    const auto members=s.model.ports[size_t(root)].members;buffer<uint64_t> exact{*s.budgets.controller,true};
    for(uint64_t i=0;i<members.count;++i){if(!take()||!exact.push(s.model.members[size_t(members.first+i)],err))return false;s.budgets.controller->note_copy(sizeof(uint64_t));}
    // Persist the original epoch key coordinate, never a rebound current port
    // ordinal. The epoch already owns its complete immutable member identity.
    uint64_t epoch_key=local::none;
    for(size_t i=0;i<s.cursor.part_keys.size();++i){if(!take())return false;const auto set=s.cursor.part_keys[i];
      if(set.count!=exact.size())continue;
      bool same=true;
      for(size_t j=0;j<exact.size();++j){if(!take())return false;if(s.cursor.part_members[size_t(set.first+j)]!=exact[j]){same=false;break;}}
      if(same){if(epoch_key!=local::none)return fail(err,errc::invalid_graph,i,"prepared initial member key is ambiguous");epoch_key=i;}}
    if(epoch_key==local::none)return fail(err,errc::invalid_graph,root,"prepared part is absent from the owned epoch keys");
    p.record.part=epoch_key;
    p.cut=local::none;
    for(uint64_t id=0;id<s.carrier().node_count();++id){if(!take())return false;const auto* n=s.carrier().node(id);if(n->clade.count!=exact.size())continue;
      auto cursor=s.carrier().begin_clade(id);uint64_t leaf{};bool same=true;
      for(const auto expected_leaf:exact){if(!take())return false;if(!s.carrier().next_clade(cursor,leaf)||leaf!=expected_leaf){same=false;break;}}
      if(same){if(p.cut!=local::none)return fail(err,errc::invalid_graph,id,"prepared part membership is ambiguous");p.cut=id;}}
    if(p.cut==local::none||p.cut==s.carrier().root()||exact.size()>s.cursor.policy.whole.max_leaves)
      return fail(err,errc::invalid_graph,root,"prepared refinement needs a proper admitted PLAN part");
    buffer<rs_conditional_chart_choice> word{*s.budgets.controller,true};local::metrics keyed{};
    const bool worded=local::identity_word(s.model,root,word,*s.budgets.controller,*s.budgets.scratch,limits(gates),keyed,err);
    if(!absorb(s,keyed.work,p.progress.preparation_work,err)||!worded)return false;
    buffer<uint64_t> key{*s.budgets.controller,true};local::metrics expanded{};
    const bool expanded_ok=local::refinement_word_key(s.model,root,{word.data(),word.size()},{exact.data(),exact.size()},{},&key,
      *s.budgets.scratch,limits(gates),expanded,err);
    if(!absorb(s,expanded.work,p.progress.preparation_work,err)||!expanded_ok)return false;
    local::endpoint seed{*s.budgets.controller};uint64_t copied{};bool stopped{};
    const bool assigned=seed.assign({key.data(),key.size()},{exact.data(),exact.size()},0,0,limits(gates),copied,stopped,err);
    p.progress.cancelled|=stopped;if(!absorb(s,copied,p.progress.preparation_work,err)||!assigned)return false;
    buffer<uint64_t> protection{*s.budgets.scratch,true};
    const auto protect=[&](local::range set) noexcept {
      uint64_t found=local::none;
      for(uint64_t id=0;id<s.carrier().node_count();++id){if(!take())return false;const auto* n=s.carrier().node(id);if(n->clade.count!=set.count)continue;
        auto cursor=s.carrier().begin_clade(id);uint64_t leaf{};bool same=true;
        for(uint64_t i=0;i<set.count;++i){if(!take())return false;if(!s.carrier().next_clade(cursor,leaf)||leaf!=s.model.members[size_t(set.first+i)]){same=false;break;}}
        if(same){if(found!=local::none)return fail(err,errc::invalid_graph,id,"prepared protection is ambiguous");found=id;}}
      if(found==local::none)return fail(err,errc::invalid_graph,0,"prepared required clade is absent");
      for(const auto old:protection){if(!take())return false;if(old==found)return true;}
      if(!take()||!protection.push(found,err))return false;
      s.budgets.scratch->note_copy(sizeof(uint64_t));return true;
    };
    if(!protect(s.model.primary))return false;
    for(const auto set:s.model.protected_members)if(!protect(set))return false;
    for(const auto& port:s.model.ports)if(port.role==rs_conditional_port_role::mandatory&&!protect(port.members))return false;
    local::metrics planned{};uint64_t reserve{};
    const bool planned_ok=local::staging_headroom(s.carrier(),s.model,s.cursor,exact.size(),protection.size(),*s.budgets.scratch,limits(gates),reserve,planned,err,requested.retain);
    // Publication constructs bounded owning views and acquires their refs;
    // immutable key/member payloads are not copied into a second bank.
    uint64_t export_work{};
    if(!checked_mul(requested.retain,3,export_work)||
       !checked_add(export_work,1024,export_work))return fail(err,errc::overflow,0,"prepared export reserve overflows");
    if(continued&&!checked_add(export_work,numerical::terminal_capture_work+numerical::terminal_export_work+38+16,export_work))
      return fail(err,errc::overflow,0,"prepared terminal export reserve overflows");
    if(!absorb(s,planned.work,p.progress.preparation_work,err)||!planned_ok||!checked_add(reserve,gates,p.publication_reserve)||
       !checked_add(p.publication_reserve,export_work,p.publication_reserve))
      return err.code!=errc::none?false:fail(err,errc::overflow,0,"prepared publication reserve overflows");
    if(!limits(p.publication_reserve).work.max_work)
      return fail(err,errc::resource_limit,p.publication_reserve,"prepared begin cannot reserve finite postsearch publication");
    const bool contextual=selected?
      p.profile.initialize_cached(p.context,s.carrier(),p.cut,*selected,*s.budgets.context,*s.budgets.scratch,limits(gates),p.progress.context,err):
      p.profile.initialize(p.context,s.carrier(),p.cut,*s.budgets.context,*s.budgets.scratch,limits(gates),p.progress.context,err);
    p.progress.cancelled|=p.progress.context.cancelled;
    if(!absorb(s,p.progress.context.work,p.progress.preparation_work,err)||!contextual)return false;
    if(p.progress.context.baseline_total!=p.progress.source.score||p.progress.context.baseline_ua!=p.progress.source.ua_score)
      return fail(err,errc::invalid_graph,p.cut,"prepared context and fresh whole baseline differ");
    auto local_policy=s.cursor.policy.search.local;local_policy.kernel=limits(gates);local_policy.workers=1;
    const bool built=numerical::access::initialize(p.problem,p.context,protection.data(),protection.size(),seed,*s.budgets.local_owner,*s.budgets.scratch,
      local_policy,p.progress.preparation,err);
    p.progress.cancelled|=p.progress.preparation.cancelled;
    if(!absorb(s,p.progress.preparation.work,p.progress.preparation_work,err)||!built)return false;
    p.progress.active_classes=p.progress.preparation.patterns.active_classes;p.progress.invariant_classes=p.progress.preparation.patterns.invariant_classes;
    numerical::prepared_search_metrics numeric{};auto policy=p.policy;policy.kernel=limits(p.publication_reserve);
    if(!policy.kernel.work.max_work)
      return fail(err,errc::resource_limit,p.publication_reserve,"prepared begin cannot reserve finite numerical WORK");
    const bool ready=numerical::access::begin_prepared(p.problem,p.profile,starts,count,policy,*s.budgets.controller,
      continued?&s.refinement.terminals:nullptr,continued,p.search,numeric,err);
    const bool charged=absorb(s,numeric.work,p.progress.preparation_work,err);
    const bool observed=observe_numeric(p,numeric,err);return charged&&observed&&ready;
  }();
  if(!done){const bool stopped=p.progress.cancelled||linked.stop_requested();
    if(err.code==errc::none)fail(err,stopped?errc::resource_limit:errc::invalid_graph,0,"prepared begin did not complete");
    close(s,report,err,false,stopped);return false;}
  expose(s,report);return true;
}

rs_local_refinement_outcome rs_local_domain::advance_prepared_refinement(rs_local_query_basis expected,uint64_t neighborhoods,
    rs_context_limits requested,rs_local_prepared_metrics& report,error& err,ogi::stop_token cancellation) noexcept {
  return advance_prepared_refinement(expected,rs_local_prepared_quantum{neighborhoods,0},requested,report,err,cancellation);
}
rs_local_refinement_outcome rs_local_domain::advance_prepared_refinement(rs_local_query_basis expected,rs_local_prepared_quantum quantum,
    rs_context_limits requested,rs_local_prepared_metrics& report,error& err,ogi::stop_token cancellation) noexcept {
  report={};err={};if(!data_||!data_->prepared)return fail(err,errc::invalid_graph,0,"prepared advance needs an open session"),rs_local_refinement_outcome::unavailable;
  auto& s=*data_;auto& p=*s.prepared;expose(s,report);
  if(expected.owner!=this||expected.generation!=generation_||expected.revision!=s.model.revision||expected.revision!=p.basis.revision){
    report.stale=true;return fail(err,errc::invalid_graph,0,"prepared advance basis is foreign or stale"),rs_local_refinement_outcome::unavailable;}
  if(!quantum.neighborhoods||quantum.neighborhoods>512||quantum.spr_cuts>100000||!requested.work.max_work||!requested.max_classes||!requested.tile_classes||requested.tile_classes>64)
    return fail(err,errc::invalid_graph,0,"prepared advance needs a bounded neighborhood quantum"),rs_local_refinement_outcome::unavailable;
  if(numerical::access::prepared_terminal(*p.search))
    return fail(err,errc::invalid_graph,0,"prepared search is terminal; publish or discard its retained prefix"),rs_local_refinement_outcome::unavailable;
  uint64_t joint{};if(!checked_add(s.refinement.acquisition_trials,s.refinement.summary.candidates_scored,joint)||
      !checked_add(joint,s.refinement.summary.seed_evaluations,joint)||joint>local::experiment_joint_ceiling(s.cursor.policy))
    return fail(err,errc::invalid_graph,0,"prepared cumulative trial history is invalid"),rs_local_refinement_outcome::unavailable;
  ogi::stop_source linked{};const auto stop=[&]() noexcept{(void)linked.request_stop();};
  ogi::stop_callback caller_stop{cancellation,stop},request_stop{requested.cancellation,stop};requested.cancellation=linked.get_token();
  auto limits=remaining(s,p,p.policy.kernel,p.publication_reserve);
  limits.max_classes=minimum(limits.max_classes,requested.max_classes);limits.tile_classes=minimum(limits.tile_classes,requested.tile_classes);
  limits.cancellation=requested.cancellation;
  const auto close_reserve=prepared::terminal_cells+(s.cursor.policy.experiment==rs_locus_experiment_kind::continued_large?32:0);
  if(requested.work.max_work<=close_reserve||!limits.work.max_work||limits.max_classes<s.model.classes){
    fail(err,errc::resource_limit,0,"prepared quantum cannot admit search and terminal accounting");expose(s,report);return rs_local_refinement_outcome::unavailable;}
  limits.work.max_work=minimum(limits.work.max_work,requested.work.max_work-close_reserve);
  if(s.cursor.policy.experiment==rs_locus_experiment_kind::continued_large&&limits.work.max_work<=numerical::terminal_capture_work){
    fail(err,errc::resource_limit,0,"prepared quantum cannot admit terminal capture accounting");expose(s,report);return rs_local_refinement_outcome::unavailable;}
  numerical::prepared_search_metrics numeric{};
  const auto trial_limit=local::experiment_joint_ceiling(s.cursor.policy);
  const auto remaining_trials=trial_limit-joint;
  const auto allowed_trials=quantum.trials?minimum(quantum.trials,remaining_trials):remaining_trials;
  const bool advanced=numerical::access::advance_prepared(*p.search,quantum,allowed_trials,limits,numeric,err);
  const bool charged=charge_numeric(s,p,numeric,err);p.progress.cancelled|=linked.stop_requested();
  if(!charged||p.progress.cancelled||(!advanced&&err.code!=errc::resource_limit)){
    if(err.code==errc::none)fail(err,errc::resource_limit,0,"prepared quantum cancelled");
    close(s,report,err,false,p.progress.cancelled);return rs_local_refinement_outcome::unavailable;}
  expose(s,report);return numeric.completed?rs_local_refinement_outcome::complete:rs_local_refinement_outcome::retained_incomplete;
}

rs_local_refinement_outcome rs_local_domain::publish_prepared_refinement(rs_local_query_basis expected,rs_context_limits requested,
    rs_local_prepared_metrics& report,error& err,ogi::stop_token cancellation) noexcept {
  report={};err={};if(!data_||!data_->prepared)return fail(err,errc::invalid_graph,0,"prepared publication needs an open session"),rs_local_refinement_outcome::unavailable;
  auto& s=*data_;auto& p=*s.prepared;expose(s,report);
  if(expected.owner!=this||expected.generation!=generation_||expected.revision!=s.model.revision||expected.revision!=p.basis.revision){
    report.stale=true;return fail(err,errc::invalid_graph,0,"prepared publication basis is foreign or stale"),rs_local_refinement_outcome::unavailable;}
  if(!requested.work.max_work||!requested.max_classes||!requested.tile_classes||requested.tile_classes>64)
    return fail(err,errc::invalid_graph,0,"prepared publication needs explicit finite WORK"),rs_local_refinement_outcome::unavailable;
  ogi::stop_source linked{};const auto stop=[&]() noexcept{(void)linked.request_stop();};
  ogi::stop_callback caller_stop{cancellation,stop},request_stop{requested.cancellation,stop};requested.cancellation=linked.get_token();
  const bool continued=s.cursor.policy.experiment==rs_locus_experiment_kind::continued_large;
  const auto terminal=prepared::terminal_cells+(continued?32+38+16:0);
  uint64_t gates{};
  if(!checked_mul(p.whole_work,3,gates)||!checked_add(gates,terminal,gates))
    return fail(err,errc::overflow,0,"prepared publication verification reserve overflows"),rs_local_refinement_outcome::unavailable;
  const auto entry=s.cursor.acquisition.spent;auto all=remaining(s,p,requested,0);
  if(all.work.max_work<terminal){
    fail(err,errc::resource_limit,0,"prepared publication cannot admit terminal accounting");return rs_local_refinement_outcome::unavailable;}
  const local::refinement_call_budget call{entry,all.work.max_work,all.max_classes,all.tile_classes};
  const auto publication_limits=[&](uint64_t reserve) noexcept {
    auto out=remaining(s,p,requested,reserve);
    const auto used=s.cursor.acquisition.spent-entry;
    const auto left=used<=call.operation_limit?call.operation_limit-used:0;
    out.work.max_work=minimum(out.work.max_work,reserve<=left?left-reserve:0);return out;
  };
  bool completed=p.progress.completed;
  const bool published=[&]() noexcept {
    local::terminal_bank terminals;
    const auto release_staged=[&]() noexcept {
      if(!continued)return;
      uint64_t retired{};
      for(const auto& entry:terminals.entries)if(entry.value)retired+=2;
      if(retired){
        (void)absorb(s,retired,p.progress.control_work,err);
        for(auto& entry:terminals.entries)if(entry.value){entry.value.clear();s.budgets.controller->note_copy(sizeof(local::endpoint_handle));}
      }
    };
    struct staged_cleanup {const decltype(release_staged)& call;~staged_cleanup(){call();}} cleanup{release_staged};
    local::collection endpoints{*s.budgets.controller};numerical::prepared_search_metrics numeric{};
    const bool exported=numerical::access::export_prepared(*p.search,endpoints,publication_limits(gates),numeric,err);
    if(!charge_numeric(s,p,numeric,err)||!exported)return false;
    if(linked.stop_requested()||numeric.cancelled)return fail(err,errc::resource_limit,0,"prepared publication cancelled");
    if(!endpoints.usable()||!endpoints.count()||endpoints.count()>p.policy.retain)
      return fail(err,errc::invalid_graph,0,"prepared publication has no complete bounded endpoint union");
    if(continued){
      const bool captured=numerical::access::export_terminals(*p.search,terminals,publication_limits(gates),numeric,err);
      if(!charge_numeric(s,p,numeric,err)||!captured)return false;
      if(linked.stop_requested()||numeric.cancelled)return fail(err,errc::resource_limit,0,"prepared terminal capture cancelled");
    }
    err={};local::contribution_stage stage{s.budgets};const auto before=s.cursor.acquisition.spent;
    const bool staged=rs_local_domain_access::prepare_contributions(s,p.problem,p.cut,endpoints,p.whole_work,terminal,&call,stage,err,linked.get_token());
    p.progress.staging_work+=s.cursor.acquisition.spent-before;if(!staged)return false;
    const auto before_final=s.cursor.acquisition.spent;
    const bool verified=rs_local_domain_access::verify_boundary(s,p.whole_work,terminal,&call,stage,err,linked.get_token());
    p.progress.verification_work+=s.cursor.acquisition.spent-before_final;if(!verified)return false;
    // The rich round is additive. A local strict winner whose rebase would
    // retire an old optional definition/context is a paid Unsupported result,
    // before either carrier/language commit. Legacy prepared callers retain
    // their original policy; the private selected route opts into preservation.
    if(p.preserve_language&&(stage.retired_ports||stage.retired_contexts))
      return fail(err,errc::unsupported,p.root,"part round adoption would retire retained optional language");
    if(linked.stop_requested())return fail(err,errc::resource_limit,0,"prepared publication cancelled before commit");
    const auto used=s.cursor.acquisition.spent-entry;
    const auto install_work=continued?22+s.refinement.terminals.count+terminals.count:0;
    if(used>call.operation_limit||call.operation_limit-used<prepared::terminal_cells+(continued?32:0)+install_work)
      return fail(err,errc::resource_limit,0,"prepared publication lost terminal accounting reserve");
    uint64_t retired_ports{},retired_contexts{};
    if(!checked_add(s.progress.retired_ports,stage.retired_ports,retired_ports)||
       !checked_add(s.progress.retired_contexts,stage.retired_contexts,retired_contexts))return fail(err,errc::overflow,0,"prepared retirement counters overflow");
    if(continued&&!absorb(s,install_work,p.progress.control_work,err))return false;
    // The new bank and language/carrier share one nonfallible commit. All
    // payloads are already pinned; replacement only moves refs and releases
    // old refs through the stable external provider, with no allocation.
    if(continued){auto& bank=s.refinement.terminals;
      for(unsigned i=0;i<8;++i){
        bank.entries[i].value=static_cast<local::endpoint_handle&&>(terminals.entries[i].value);
        bank.entries[i].provenance=terminals.entries[i].provenance;
      }
      bank.attempt=p.record.ordinal;bank.input_revision=p.record.input_revision;
      bank.result_revision=stage.changed?stage.model.revision:s.model.revision;
      bank.part=p.record.part;bank.count=terminals.count;bank.spr_policy=terminals.spr_policy;
      s.budgets.controller->note_copy(8*(sizeof(local::endpoint_handle)+sizeof(rs_local_prepared_terminal))+
        5*sizeof(uint64_t)+sizeof(rs_local_prepared_spr_policy));
    }
    p.progress.winner=stage.winner;p.progress.round=stage.round;p.progress.final=stage.final;
    p.record.new_contexts=stage.new_contexts;p.record.retired_ports=stage.retired_ports;p.record.retired_contexts=stage.retired_contexts;p.record.adopted=stage.adopted;
    if(stage.changed){control::exchange(s.language,stage.language);rs_local_domain_access::exchange_values(s.model,stage.model);}
    if(stage.adopted)s.active=stage.target;
    s.verification=stage.final;s.progress.whole_backings=stage.whole_backings;
    s.progress.retired_ports=retired_ports;s.progress.retired_contexts=retired_contexts;return true;
  }();
  const bool stopped=p.progress.cancelled||linked.stop_requested();
  if(!published&&err.code==errc::none)fail(err,stopped?errc::resource_limit:errc::invalid_graph,0,"prepared publication did not complete");
  close(s,report,err,published,stopped);
  return published?(completed?rs_local_refinement_outcome::complete:rs_local_refinement_outcome::retained_incomplete):rs_local_refinement_outcome::unavailable;
}

bool rs_local_domain::discard_prepared_refinement(rs_local_prepared_metrics& report,error& err) noexcept {
  report={};err={};if(!data_||!data_->prepared)return fail(err,errc::invalid_graph,0,"prepared discard needs an open session");
  // Discard retires only unpublished part alternatives. Actual preparation,
  // trials and search WORK remain spent in the enclosing durable owner.
  close(*data_,report,err,false,false,true);return true;
}
} // namespace ogi_phylo
