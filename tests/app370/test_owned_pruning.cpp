#include "pruning_math.hpp"
#include "pruning_fault.hpp"
#include <unistd.h>

namespace t=app370;namespace q=app369;
using namespace ogi_phylo;
namespace {
struct counts {uint64_t queries{},success{},failure{},partial{},fallback{},exact_controls{},stale{},aliases{},short_prefixes{};} count{};
rs_chart_session_limits limits(uint64_t work=q::work,uint64_t tile=1){auto out=q::limits(work);out.family.kernel.tile_classes=tile;return out;}
rs_local_query_summary summary(const rs_local_domain& owner){rs_local_query_summary out{};error e{};CHECK370(owner.inspect_query(out,e));return out;}
uint64_t phase_sum(const rs_local_query_metrics& m){uint64_t sum{};for(auto x:{m.search_work,m.transfer_work,m.identity_work,m.rebase_work,m.compile_work,m.inventory_work,m.verification_work,m.control_work})sum=t::plus(sum,x);return sum;}
struct before {rs_local_domain_metrics owner{};q::language language{};q::tree tree{};rs_local_query_summary queries{};};
before capture(q::fixture& f){return {q::inspect(f.domain),f.values(),f.current(),summary(f.domain)};}
void same_owner(q::fixture& f,const before& b){
  const auto now=q::inspect(f.domain);const auto tree=f.current();
  CHECK370(now.revision==b.owner.revision&&now.score==b.owner.score&&now.ua==b.owner.ua&&q::old::same_language(f.values(),b.language)&&q::old::same_ordered(tree,tree.root,b.tree,b.tree.root));
}
struct result {rs_local_query_metrics m{};app370_fault::control fault{};rs_scaffold_outcome outcome{};error problem{};};
// Failure-only public observation. No query/scorer/provider call or counter
// mutation occurs here, and no assertion or equation below is relaxed.
void counter_diagnostic(const char* assertion,const result& r,uint64_t classes,rs_chart_session_limits policy){
  const auto& m=r.m;const auto& session=m.search;const auto& s=session.search;const auto& p=s.pruning;const auto& last=session.last_prefix;
  fprintf(stderr,"App370_COUNTERS assertion=%s phase=%s owner_classes=%llu requested_work=%llu requested_tile=%llu requested_max_classes=%llu outcome=%u error=%u error_offset=%llu attempted=%u finished=%u adopted=%u retained=%u published=%u cancelled=%u stale=%u outer_work=%llu search_phase_work=%llu\n",
    assertion,t::phase,(unsigned long long)classes,(unsigned long long)policy.family.kernel.work.max_work,(unsigned long long)policy.family.kernel.tile_classes,(unsigned long long)policy.family.kernel.max_classes,
    unsigned(r.outcome),unsigned(r.problem.code),(unsigned long long)r.problem.offset,unsigned(m.attempted),unsigned(m.finished),unsigned(m.adopted),unsigned(m.retained),unsigned(m.published),unsigned(m.cancelled),unsigned(m.stale),(unsigned long long)m.work,(unsigned long long)m.search_work);
  fprintf(stderr,"App370_COUNTERS numerical status=%u outcome=%u stop=%u stop_error=%u completed=%u optimal=%u work=%llu bound_work=%llu prefix_transactions=%llu dp_attempts=%llu full_bounds=%llu partial_sufficient_prunes=%llu pruned_prefixes=%llu exact_leaves=%llu identity_skipped=%llu bound_tiles=%llu bound_classes=%llu bound_node_class_cells=%llu provisional_gains=%llu witness_attempts=%llu whole_score_attempts=%llu whole_scores_completed=%llu lower=%llu upper=%llu\n",
    unsigned(s.status),unsigned(s.outcome),unsigned(s.stop),unsigned(s.stop_error.code),unsigned(s.completed),unsigned(s.optimal),(unsigned long long)s.work,(unsigned long long)s.bound_work,
    (unsigned long long)s.prefix_transactions,(unsigned long long)s.dp_attempts,(unsigned long long)s.bounds_completed,(unsigned long long)p.sufficient_prunes,(unsigned long long)s.pruned_prefixes,(unsigned long long)s.exact_leaves_completed,(unsigned long long)s.identity_skipped,
    (unsigned long long)s.bound_tiles,(unsigned long long)s.bound_classes_completed,(unsigned long long)s.bound_node_class_cells,(unsigned long long)s.provisional_gains,(unsigned long long)s.witness_attempts,(unsigned long long)s.whole_score_attempts,(unsigned long long)s.whole_scores_completed,(unsigned long long)s.lower_bound,(unsigned long long)s.upper_bound);
  fprintf(stderr,"App370_COUNTERS pruning requested=%u baseline_ready=%u fallback=%u baseline_classes=%llu capacity=%llu charge=%llu capture_work=%llu lookup_work=%llu lookups=%llu last_valid=%u last_exact=%u last_sufficient=%u last_classes=%llu last_lower=%llu\n",
    unsigned(p.requested),unsigned(p.baseline_ready),unsigned(p.fallback),(unsigned long long)p.baseline_classes,(unsigned long long)p.capacity_bytes,(unsigned long long)p.charge_bytes,(unsigned long long)p.capture_work,(unsigned long long)p.lookup_work,(unsigned long long)p.lookups,
    unsigned(p.last_valid),unsigned(p.last_exact),unsigned(p.last_sufficient),(unsigned long long)p.last_classes,(unsigned long long)p.last_lower_bound);
  fprintf(stderr,"App370_COUNTERS committed session_phase=%u session_version=%llu session_work=%llu admission_work=%llu advances=%llu prefixes_completed=%llu last_prefix_present=%u last_prefix_exact=%u last_prefix_depth=%llu last_prefix_first=%llu last_prefix_words=%llu last_prefix_lower=%llu summary_verified=%u summary_rank_available=%u summary_search_completed=%u summary_optimal=%u\n",
    unsigned(session.phase),(unsigned long long)session.version,(unsigned long long)session.work,(unsigned long long)session.admission_work,(unsigned long long)session.advances,(unsigned long long)session.prefixes_completed,
    unsigned(last.present),unsigned(last.bound_exact),(unsigned long long)last.depth,(unsigned long long)last.first,(unsigned long long)last.words,(unsigned long long)last.lower_bound,
    unsigned(m.summary.last.verified),unsigned(m.summary.last.rank_available),unsigned(m.summary.last.search_completed),unsigned(m.summary.last.optimal));
}
result invoke(q::fixture& f,rs_chart_session_limits policy=limits(),app370_fault::control fault={},ogi::stop_token stop={}){
  const auto b=capture(f);result out{};app370_fault::arm(fault);
  out.outcome=f.domain.query_and_adopt(q::basis(f.domain),policy,out.m,out.problem,stop);out.fault=app370_fault::disarm();
  const auto a=q::inspect(f.domain);const auto& m=out.m;const auto& sp=m.search.search;const auto& p=sp.pruning;
  CHECK370(m.work==phase_sum(m)&&a.allowances.work_spent>=b.owner.allowances.work_spent&&m.work==a.allowances.work_spent-b.owner.allowances.work_spent&&m.work<=policy.family.kernel.work.max_work);
  CHECK370(a.allowances.work_spent<=a.allowances.work_limit&&a.allowances.persistence_spent==b.owner.allowances.persistence_spent);
  CHECK370(a.loci==b.owner.loci&&a.moves==b.owner.moves&&a.starts==b.owner.starts&&a.adoptions==b.owner.adoptions&&a.next_rng==b.owner.next_rng&&a.new_contexts==b.owner.new_contexts&&a.changed_parts==b.owner.changed_parts&&a.no_change==b.owner.no_change);
  CHECK370(!m.secondary.current&&m.secondary.peak<=m.secondary.limit&&m.secondary.scratch_peak<=m.secondary.peak&&!f.roles.scratch.current()&&!f.roles.scratch.scratch_current());
  CHECK370(m.search.work<=m.search_work&&m.source.work<=m.verification_work&&m.winner.work<=m.transfer_work);
  CHECK370(p.capture_work<=m.search_work&&p.lookup_work<=m.search_work&&p.capacity_bytes<=p.charge_bytes&&p.charge_bytes<=64*q::mib);
  if(p.baseline_ready)CHECK370(p.requested&&!p.fallback&&p.baseline_classes==b.owner.classes&&p.capacity_bytes>=t::times(8,p.baseline_classes));
  if(p.fallback)CHECK370(p.requested&&!p.baseline_ready&&!p.sufficient_prunes);
  // Numeric proof diagnostics can survive a later failed transaction unwind.
  // Committed coverage relationships are checked only after outer success.
  if(m.finished){
    CHECK370(t::plus(sp.bounds_completed,p.sufficient_prunes)<=sp.dp_attempts&&p.sufficient_prunes<=sp.pruned_prefixes);
    // These totals include the completed unconditional root pass; prefix
    // attempt/full-bound counters do not. A finished outer transaction has
    // that full root even if its inner search is retained-incomplete. Earlier
    // failed preparation makes no such full-root promise and stays outside.
    const auto minimum_classes=t::times(t::plus(sp.bounds_completed,1),b.owner.classes);
    const auto maximum_classes=t::times(t::plus(sp.dp_attempts,1),b.owner.classes);
    if(!(sp.bound_classes_completed>=minimum_classes&&sp.bound_classes_completed<=maximum_classes))
      counter_diagnostic("completed-class-range",out,b.owner.classes,policy);
    CHECK370(sp.bound_classes_completed>=minimum_classes&&sp.bound_classes_completed<=maximum_classes);
  }
  if(!p.last_valid)CHECK370(!p.last_lower_bound);
  else{
    CHECK370(p.last_classes<=b.owner.classes);
    if(p.last_exact)CHECK370(p.last_classes==b.owner.classes);
    if(p.last_sufficient&&!p.last_exact)CHECK370(p.last_classes<b.owner.classes);
  }
  if(m.attempted){
    ++count.queries;const auto s=summary(f.domain);CHECK370(s.attempts==b.queries.attempts+1&&s.work==t::plus(b.queries.work,m.work));
    CHECK370(s.last.before_work==b.owner.allowances.work_spent&&s.last.after_work==a.allowances.work_spent&&s.last.work==m.work&&s.last.loci==b.owner.loci);
  }
  if(m.finished){
    ++count.success;CHECK370(out.outcome==rs_scaffold_outcome::complete||out.outcome==rs_scaffold_outcome::retained_incomplete);
    const auto tree=f.current();const auto truth=q::score(tree,f.input);
    CHECK370(a.score==truth.total&&a.ua==truth.ua&&m.source.completed&&m.source.score==b.owner.score&&m.source.ua_score==b.owner.ua&&m.retained);
    if(m.adopted)CHECK370(m.published&&a.score<b.owner.score&&a.revision>b.owner.revision&&m.winner.completed&&m.round.completed&&m.final.completed&&m.final.score==truth.total&&m.final.ua_score==truth.ua);
    else{CHECK370(!m.published);same_owner(f,b);}
    if(m.summary.last.search_completed){const auto exact=q::enumerate(b.language,b.tree,f.input);CHECK370(a.score==exact.best.total&&m.summary.last.optimal);}
  }else{
    ++count.failure;CHECK370(out.outcome==rs_scaffold_outcome::unavailable&&out.problem.code!=errc::none&&!m.adopted&&!m.published);same_owner(f,b);
    if(m.attempted)CHECK370(!m.summary.last.verified&&!m.summary.last.search_completed&&!m.summary.last.optimal&&!m.summary.last.rank_available&&!m.summary.last.candidate_total&&!m.summary.last.candidate_ua);
  }
  count.partial+=p.sufficient_prunes;count.fallback+=p.fallback;
  return out;
}
void finish_and_drain(q::fixture& f){
  error e{};const auto tree=f.current();rs_fold alias{};rs_local_domain_metrics m{};
  CHECK370(f.domain.finish(alias,m,e)&&alias.usable());f.domain.reset();
  q::verify(alias,tree,f.input);q::old::retire(alias);f.check_retired();++count.aliases;
}
void exact_legacy(q::fixture& f){
  error e{};const auto* language=f.domain.language_view(e);CHECK370(language);
  memory_budget primary{64*q::mib},alternate{64*q::mib},domain{64*q::mib},scratch{64*q::mib};
  {
    rs_conditional_chart_session session{};rs_conditional_chart_search_metrics begun{};
    CHECK370(language->begin_search(session,{.memory=&primary},alternate,domain,scratch,limits(),begun,e));
    CHECK370(!begun.session.search.pruning.requested);
    rs_conditional_chart_session_metrics state{};CHECK370(session.advance(100000,state,e)&&state.search.completed);
    CHECK370(!state.search.pruning.requested&&!state.search.pruning.baseline_ready&&!state.search.pruning.sufficient_prunes&&(!state.last_prefix.present||state.last_prefix.bound_exact));
    rs_fold output{};CHECK370(session.finish(output,state,e));const auto truth=q::score(q::old::old::read_tree(output),f.input);
    CHECK370(truth.total==189);session.reset();q::old::retire(output);++count.exact_controls;
  }
  CHECK370(!primary.current()&&!alternate.current()&&!domain.current()&&!scratch.current());
}
result positive(uint64_t tile=1){
  q::fixture f{};f.setup();t::finite truth{f};truth.law();f.retire_inputs();truth.public_exact(f);exact_legacy(f);
  error e{};rs_fold old_output{};rs_local_domain_metrics old_metrics{};CHECK370(f.domain.finish(old_output,old_metrics,e));
  const auto r=invoke(f,limits(q::work,tile));const auto& sp=r.m.search.search;const auto& p=sp.pruning;
  CHECK370(r.m.finished&&r.m.adopted&&r.m.summary.last.search_completed&&q::inspect(f.domain).score==189&&p.requested&&p.baseline_ready&&!p.fallback&&p.baseline_classes==6&&p.sufficient_prunes>0);
  // This fixture has six classes. A partial tile4 proof can omit only the
  // later two-class tile. All four classes of its first tile must be charged.
  // Aggregate classes/tiles also contain the one full unconditional root.
  if(tile==4){
    const auto full_passes=t::plus(sp.bounds_completed,1);
    const auto expected_classes=t::plus(t::times(6,full_passes),t::times(4,p.sufficient_prunes));
    const auto expected_tiles=t::plus(t::times(2,full_passes),p.sufficient_prunes);
    if(!(sp.dp_attempts==t::plus(sp.bounds_completed,p.sufficient_prunes)&&sp.bound_classes_completed==expected_classes&&sp.bound_tiles==expected_tiles))
      counter_diagnostic("tile4-full-and-partial-equations",r,6,limits(q::work,tile));
    CHECK370(sp.dp_attempts==t::plus(sp.bounds_completed,p.sufficient_prunes));CHECK370(sp.bound_classes_completed==expected_classes);CHECK370(sp.bound_tiles==expected_tiles);
  }
  CHECK370(p.sufficient_prunes<=sp.pruned_prefixes&&sp.exact_leaves_completed<=sp.bounds_completed);
  q::verify(old_output,f.literal,f.input);q::old::retire(old_output);
  printf("App370 live-pruning tile=%llu baseline_classes=%llu dp_attempts=%llu full_bounds=%llu partial_prunes=%llu visits=%llu tiles=%llu exact_leaves=%llu final=189\n",(unsigned long long)tile,(unsigned long long)p.baseline_classes,(unsigned long long)sp.dp_attempts,(unsigned long long)sp.bounds_completed,(unsigned long long)p.sufficient_prunes,(unsigned long long)sp.bound_classes_completed,(unsigned long long)sp.bound_tiles,(unsigned long long)sp.exact_leaves_completed);
  finish_and_drain(f);return r;
}
void work_failures(const result& normal){
  CHECK370(normal.m.work>1&&normal.m.search.search.dp_attempts>0);
  auto numeric_work_stop=[](const result& r){const auto& s=r.m.search.search;const auto& p=s.pruning;
    return p.baseline_ready&&!p.fallback&&s.dp_attempts>0&&!s.completed&&!s.optimal&&
      s.stop==rs_chart_optimize_stop::resource_limit&&s.stop_error.code==errc::resource_limit&&
      !p.last_valid&&!p.last_lower_bound;
  };
  struct sample {uint64_t cap{},classes{},dp{},full{},tiles{},visits{},cells{};bool finished{},verified{},committed_prefix{};} partial{};
  uint64_t partial_samples{};
  auto observe_partial=[&](const result& r,uint64_t cap){const auto& s=r.m.search.search;const auto& p=s.pruning;
    if(numeric_work_stop(r)&&p.last_classes>0&&p.last_classes<6){
      if(!partial_samples)partial={cap,p.last_classes,s.dp_attempts,s.bounds_completed,s.bound_tiles,s.bound_classes_completed,s.bound_node_class_cells,r.m.finished,r.m.summary.last.verified,r.m.search.last_prefix.present};
      ++partial_samples;
    }
  };
  // Locate the first actual prefix admission using only public counters.
  // At most32 probes because the held request WORK is four billion. There is
  // no assumed allocation site, operation count or private phase threshold.
  uint64_t low=1,high=normal.m.work,probes{};
  while(low<high){
    const auto cap=low+(high-low)/2;q::fixture f{};f.setup();f.retire_inputs();
    const auto r=invoke(f,limits(cap));CHECK370(!r.m.search.search.pruning.fallback);
    observe_partial(r,cap);
    if(r.m.search.search.dp_attempts)high=cap;else low=cap+1;
    finish_and_drain(f);++probes;CHECK370(probes<=32);
  }
  {q::fixture f{};f.setup();f.retire_inputs();const auto before=capture(f);const auto r=invoke(f,limits(low));const auto& sp=r.m.search.search;
   observe_partial(r,low);
   if(!numeric_work_stop(r))
     counter_diagnostic("first-DP-WORK-threshold",r,6,limits(low));
   CHECK370(numeric_work_stop(r)&&!r.m.adopted&&!r.m.published&&!r.m.cancelled&&!r.m.stale);
   same_owner(f,before);
   if(r.m.finished){
     // The prefix failed numerically; the retained whole has its own fresh
     // verification. Its verified/rank flags are not a completed bound proof.
     CHECK370(r.outcome==rs_scaffold_outcome::retained_incomplete&&r.problem.code==errc::none&&r.m.retained&&r.m.summary.last.verified&&r.m.summary.last.rank_available);
     CHECK370(!r.m.summary.last.search_completed&&!r.m.summary.last.optimal&&r.m.summary.last.stop==sp.stop&&r.m.summary.last.candidate_total==before.owner.score&&r.m.summary.last.candidate_ua==before.owner.ua);
   }else{
     CHECK370(r.outcome==rs_scaffold_outcome::unavailable&&r.problem.code==errc::resource_limit&&!r.m.summary.last.verified&&!r.m.summary.last.rank_available&&!r.m.summary.last.search_completed&&!r.m.summary.last.optimal);
   }
   printf("App370 numeric-WORK-stop numeric_last_valid=%u numeric_last_exact=%u numeric_last_sufficient=%u numerical_full_bounds=%llu committed_whole_verified=%u\n",unsigned(sp.pruning.last_valid),unsigned(sp.pruning.last_exact),unsigned(sp.pruning.last_sufficient),(unsigned long long)sp.bounds_completed,unsigned(r.m.summary.last.verified));
   printf("App370 budgeted-prefix first_observed_attempt_WORK=%llu public_budget_queries=%llu outer_finished=%u outer_outcome=%u inner_completed=%u numeric_last_valid=%u committed_whole_verified=%u fallback=%u\n",(unsigned long long)low,(unsigned long long)(probes+1),unsigned(r.m.finished),unsigned(r.outcome),unsigned(sp.completed),unsigned(sp.pruning.last_valid),unsigned(r.m.summary.last.verified),unsigned(sp.pruning.fallback));
   ++count.short_prefixes;finish_and_drain(f);}
  // Distinct coverage: some EXISTING bounded probe must actually compute
  // positive class work before a numerical WORK stop. No new sweep/call.
  CHECK370(partial_samples>0);
  printf("App370 partial-numeric-WORK-coverage samples=%llu sampled_WORK=%llu last_classes=%llu dp_attempts=%llu full_bounds=%llu bound_tiles=%llu bound_visits=%llu bound_cells=%llu outer_finished=%u committed_whole_verified=%u committed_prefix_present=%u\n",(unsigned long long)partial_samples,(unsigned long long)partial.cap,(unsigned long long)partial.classes,(unsigned long long)partial.dp,(unsigned long long)partial.full,(unsigned long long)partial.tiles,(unsigned long long)partial.visits,(unsigned long long)partial.cells,unsigned(partial.finished),unsigned(partial.verified),unsigned(partial.committed_prefix));
  // Exercise the maximum ADMITTED owned epoch, not UINT64_MAX, which lies
  // outside its existing600e9 policy. Raw uint64 arithmetic is checked by the
  // independent math control, without claiming an inadmissible live ledger.
  // initialize() itself consumes WORK. Derive that debit from the same
  // generous public baseline, and admit it BEFORE the intended128 remainder.
  // This does not mutate a live ledger or invent a saved checkpoint/refuel.
  CHECK370(normal.m.summary.last.before_work>=113);
  const auto initialization_work=normal.m.summary.last.before_work-113;
  constexpr uint64_t admitted_cap=600000000000;
  const auto initial_remaining=t::plus(initialization_work,128);CHECK370(initial_remaining<=admitted_cap);
  q::fixture near{};near.setup(0,0,{admitted_cap,admitted_cap-initial_remaining,admitted_cap,0});
  // Valid ordinary sources, fresh destination and distinct providers: only
  // the work_limit is inadmissible. Do not invent a particular error code.
  {q::old::memory_roles refused_roles{};rs_local_domain refused{};rs_local_domain_metrics m{};error e{};
   const uint64_t protected_cuts[]{q::old::cut(near.carrier,0xffff),q::old::cut(near.carrier,0xff),q::old::cut(near.carrier,0xff00)};
   CHECK370(!refused.initialize(near.builder,near.carrier,protected_cuts[0],protected_cuts,3,31337,q::old::policy(2,2),{q::none,0,admitted_cap,0},refused_roles.budgets(),refused_roles.output(),m,e)&&e.code!=errc::none);
   refused.reset();CHECK370(refused_roles.empty());}
  near.retire_inputs();
  const auto after_initialize=q::inspect(near.domain);
  CHECK370(after_initialize.allowances.work_limit==admitted_cap&&after_initialize.allowances.persistence_limit==admitted_cap&&after_initialize.allowances.work_limit-after_initialize.allowances.work_spent==128);
  const auto r=invoke(near,limits(128));CHECK370(!r.m.finished&&q::inspect(near.domain).allowances.work_spent<=admitted_cap&&!r.m.search.search.pruning.fallback);
  printf("App370 admitted-epoch-boundary limit=%llu initialization_work=%llu remaining_after_initialize=128 query_work=%llu outer_finished=%u refused_uint64_max_limit=1\n",(unsigned long long)admitted_cap,(unsigned long long)initialization_work,(unsigned long long)r.m.work,unsigned(r.m.finished));
  finish_and_drain(near);
}
void score_failures(const result& normal){
  CHECK370(normal.fault.scores>=3);
  for(unsigned kind=0;kind<3;++kind){
    q::fixture f{};f.setup();f.retire_inputs();app370_fault::control fault{};ogi::stop_source stop{};
    if(kind==0)fault.refuse_score=1;
    if(kind==1)fault.change_ua_score=normal.fault.scores;
    if(kind==2){fault.cancel_score=normal.fault.scores;fault.cancellation=&stop;}
    const auto r=invoke(f,limits(),fault,stop.get_token());
    CHECK370(!r.m.finished&&!r.m.adopted&&!r.m.published&&!r.m.search.search.pruning.fallback);
    if(kind==2)CHECK370(stop.stop_requested()&&r.m.cancelled);
    finish_and_drain(f);
  }
}
void allocation_fallback(const result& normal){
  // The4096-event buffer is a safety ceiling, not a planned refusal sweep.
  // Narrow at most32 optional candidates using actually observed allocation
  // sizes and the public baseline capacity/charge. No site identity is assumed.
  CHECK370(normal.fault.allocations);const auto size=normal.fault.allocations<app370_fault::event_limit?normal.fault.allocations:app370_fault::event_limit;
  const auto& public_cache=normal.m.search.search.pruning;CHECK370(public_cache.baseline_ready);
  uint64_t tried[36]{},tried_count{},calls{},mandatory_failures{};bool covered{};
  auto attempt=[&](uint64_t ordinal){
    for(uint64_t i=0;i<tried_count;++i)if(tried[i]==ordinal)return;
    CHECK370(ordinal&&ordinal<=size&&tried_count<36);tried[tried_count++]=ordinal;
    q::fixture f{};f.setup();f.retire_inputs();app370_fault::control fault{};fault.fail_allocation=ordinal;
    const auto r=invoke(f,limits(),fault);++calls;const auto& sp=r.m.search.search;
    if(r.fault.allocation_hit&&!r.m.finished&&!sp.pruning.fallback)++mandatory_failures;
    if(sp.pruning.fallback){
      CHECK370(r.fault.allocation_hit&&r.m.finished&&r.m.summary.last.search_completed&&q::inspect(f.domain).score==189&&!sp.pruning.baseline_ready&&!sp.pruning.sufficient_prunes);
      CHECK370(sp.dp_attempts==sp.bounds_completed&&sp.bound_classes_completed==t::times(6,t::plus(sp.bounds_completed,1)));
      covered=true;printf("App370 optional-cache-fallback malloc_ordinal=%llu actual_size=%llu full_bounds=%llu\n",(unsigned long long)ordinal,(unsigned long long)normal.fault.bytes[ordinal-1],(unsigned long long)sp.bounds_completed);
    }
    finish_and_drain(f);
  };
  for(auto ordinal:{uint64_t{1},uint64_t{2},(size+1)/2,size})if(ordinal<=size)attempt(ordinal);
  uint64_t used_sizes[4]{},used{};
  for(unsigned group=0;group<4&&!covered;++group){
    uint64_t best_size{},distance=q::none;bool found{};
    for(uint64_t i=0;i<size;++i){const auto bytes=normal.fault.bytes[i];bool seen{};for(uint64_t j=0;j<used;++j)seen=seen||used_sizes[j]==bytes;if(seen)continue;
      const auto a=bytes>public_cache.capacity_bytes?bytes-public_cache.capacity_bytes:public_cache.capacity_bytes-bytes;
      const auto b=bytes>public_cache.charge_bytes?bytes-public_cache.charge_bytes:public_cache.charge_bytes-bytes;
      const auto near=a<b?a:b;if(!found||near<distance){best_size=bytes;distance=near;found=true;}}
    if(!found)break;used_sizes[used++]=best_size;uint64_t ordinals[app370_fault::event_limit]{},n{};
    for(uint64_t i=0;i<size;++i)if(normal.fault.bytes[i]==best_size)ordinals[n++]=i+1;
    CHECK370(n);
    if(n<=8){for(uint64_t i=0;i<n&&!covered;++i)attempt(ordinals[i]);}
    else for(uint64_t bucket=0;bucket<8&&!covered;++bucket)attempt(ordinals[bucket*(n-1)/7]);
  }
  printf("App370 allocation-coverage observed=%llu logged=%llu actual_refusal_calls=%llu mandatory_failures=%llu optional_fallback=%u\n",(unsigned long long)normal.fault.allocations,(unsigned long long)size,(unsigned long long)calls,(unsigned long long)mandatory_failures,unsigned(covered));
  CHECK370(calls<=36&&mandatory_failures&&covered);
}
void refused_old_output(){
  q::fixture f{};f.setup();f.retire_inputs();error e{};rs_fold previous{};rs_local_domain_metrics m{};
  CHECK370(f.domain.finish(previous,m,e));const auto refused=invoke(f,limits(128));
  CHECK370(!refused.m.finished&&!refused.m.published&&!refused.m.adopted);
  f.domain.reset();q::verify(previous,f.literal,f.input);q::old::retire(previous);f.check_retired();++count.aliases;
}
result failure_baseline(){
  q::fixture f{};f.setup();f.retire_inputs();const auto out=invoke(f);
  CHECK370(out.m.finished&&out.m.adopted&&out.m.summary.last.search_completed&&out.m.search.search.pruning.baseline_ready&&out.m.search.search.pruning.sufficient_prunes);
  finish_and_drain(f);return out;
}
void restore_and_stale(){
  char directory[]="/tmp/ogi-app370-XXXXXX";CHECK370(mkdtemp(directory));char archive[256]{};CHECK370(snprintf(archive,sizeof archive,"%s/initial.local",directory)>0);
  q::fixture f{};f.setup();f.retire_inputs();const auto old_basis=q::basis(f.domain);const auto before=capture(f);
  memory_budget writer{64*q::mib},reload_graph{64*q::mib},reload_fold{64*q::mib},query{64*q::mib},io{64*q::mib};
  rs_checkpoint_budgets budgets{&writer,&reload_graph,&reload_fold,&query};rs_chart_persistence_limits policy{};policy.work.max_work=q::work;policy.max_bytes=64*q::mib;policy.max_record_bytes=64*q::mib;
  error e{};rs_local_domain_persistence_metrics saved{};
  CHECK370(f.domain.checkpoint(archive,budgets,io,policy,saved,e)&&saved.completed&&saved.published);
  const auto first=invoke(f);CHECK370(first.m.finished&&first.m.adopted&&first.m.search.search.pruning.baseline_ready);
  f.domain.reset();f.check_retired();uint64_t extra{};rs_local_domain_persistence_metrics restored{};
  CHECK370(f.domain.restore(archive,f.roles.budgets(),f.roles.output(),budgets,io,policy,extra,restored,e)&&restored.completed&&restored.restored);
  same_owner(f,before);const auto fresh=q::basis(f.domain);CHECK370(fresh.owner==old_basis.owner&&fresh.generation!=old_basis.generation);
  rs_local_query_metrics denied{};const auto restored_before=q::inspect(f.domain);
  CHECK370(f.domain.query_and_adopt(old_basis,limits(),denied,e)==rs_scaffold_outcome::unavailable&&denied.stale&&!denied.attempted&&!denied.work&&!denied.search.search.pruning.baseline_ready);
  CHECK370(q::inspect(f.domain).allowances.work_spent==restored_before.allowances.work_spent);++count.stale;
  const auto again=invoke(f);CHECK370(again.m.finished&&again.m.adopted&&again.m.search.search.pruning.baseline_ready&&again.m.search.search.pruning.capture_work>0&&q::inspect(f.domain).score==189);
  finish_and_drain(f);CHECK370(!writer.current()&&!reload_graph.current()&&!reload_fold.current()&&!query.current()&&!io.current());
  CHECK370(!unlink(archive)&&!rmdir(directory));
}
}
int main(int argc,char** argv){
  const bool failures=argc==2&&!strcmp(argv[1],"--failures");CHECK370(argc==1||failures);
  if(failures){t::phase="baseline-positive-for-boundary-observers";const auto normal=failure_baseline();t::phase="work-errors-not-allocation-fallback";work_failures(normal);t::phase="fresh-score-UA-and-cancel-rollback";score_failures(normal);t::phase="old-output-after-refused-publication";refused_old_output();t::phase="one-optional-allocation-fallback";allocation_fallback(normal);}
  else{t::phase="independent-colors-UA-and-checked-arithmetic";t::raw_colors_and_UA();t::phase="finite-prefix-and-public-exact-controls";positive();t::phase="whole-executed-tile-charging";positive(4);t::phase="restored-version-fresh-baseline-and-stale-guard";restore_and_stale();}
  printf("App370 CHECKS_PASS queries=%llu success=%llu failures=%llu partial_prunes=%llu allocation_fallbacks=%llu exact_controls=%llu stale=%llu alias_drains=%llu failed_after_baseline=%llu\n",(unsigned long long)count.queries,(unsigned long long)count.success,(unsigned long long)count.failure,(unsigned long long)count.partial,(unsigned long long)count.fallback,(unsigned long long)count.exact_controls,(unsigned long long)count.stale,(unsigned long long)count.aliases,(unsigned long long)count.short_prefixes);
}
