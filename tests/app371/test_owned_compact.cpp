// App371 independently authored bounded public client. Root alone runs it.
#include "compact_fixture.hpp"
#include "../app370/pruning_fault.hpp"
#include <ogi_phylo/sampling.hpp>

namespace t=app371;namespace q=app369;namespace v=app368;namespace fault=app370_fault;
using namespace ogi_phylo;
namespace {
struct census {uint64_t queries{},finished{},unavailable{},compact{},fallback{},partial{},allocations{},work_stops{},cancellations{},stale{},flat{},aliases{};} count{};
struct result {rs_local_query_metrics m{};fault::control observation{};rs_scaffold_outcome outcome{};error problem{};};
uint64_t phase_sum(const rs_local_query_metrics& m){uint64_t out{};for(const auto n:{m.search_work,m.transfer_work,m.identity_work,m.rebase_work,m.compile_work,m.inventory_work,m.verification_work,m.control_work})out=t::plus(out,n);return out;}
void diagnostics(const result& r){const auto& m=r.m;const auto& s=m.search.search;const auto& c=s.compact;const auto& p=s.pruning;
  printf("App371 query outcome=%u error=%u finished=%u adopted=%u WORK=%llu stop=%u inner_error=%u dp=%llu full=%llu partial=%llu tiles=%llu classes=%llu compact_requested=%u plan_ready=%u responses_ready=%u compile=%llu prepare=%llu selection=%llu evaluation=%llu fixed_roots=%llu paths=%llu unary=%llu live=%llu cache_capacity=%llu cache_charge=%llu baseline_ready=%u fallback=%u\n",
    unsigned(r.outcome),unsigned(r.problem.code),unsigned(m.finished),unsigned(m.adopted),(unsigned long long)m.work,unsigned(s.stop),unsigned(s.stop_error.code),(unsigned long long)s.dp_attempts,(unsigned long long)s.bounds_completed,(unsigned long long)p.sufficient_prunes,(unsigned long long)s.bound_tiles,(unsigned long long)s.bound_classes_completed,unsigned(c.requested),unsigned(c.plan_ready),unsigned(c.responses_ready),
    (unsigned long long)c.compile_work,(unsigned long long)c.prepare_work,(unsigned long long)c.selection_work,(unsigned long long)c.evaluation_work,(unsigned long long)c.fixed_roots,(unsigned long long)c.transfer_paths,(unsigned long long)c.unary_nodes,(unsigned long long)c.live_nodes,(unsigned long long)c.cache_capacity_bytes,(unsigned long long)c.cache_charge_bytes,unsigned(p.baseline_ready),unsigned(p.fallback));
}
result invoke(t::fixture& f,rs_chart_session_limits policy=t::limits(),fault::control injection={},ogi::stop_token stop={}){
  const auto before=t::capture(f);uint64_t exact_best=q::none;
  for(const auto& w:v::words(before.values)){const auto x=t::score(v::emit(before.values,before.carrier,w),f.input);if(x.total<exact_best)exact_best=x.total;}
  CHECK371(exact_best!=q::none);result r{};fault::arm(injection);r.outcome=f.owner.query_and_adopt(t::basis(f.owner),policy,r.m,r.problem,stop);r.observation=fault::disarm();
  const auto after=t::inspect(f.owner);const auto& m=r.m;const auto& s=m.search.search;const auto& c=s.compact;const auto& p=s.pruning;diagnostics(r);++count.queries;
  CHECK371(m.work==phase_sum(m)&&after.allowances.work_spent>=before.metrics.allowances.work_spent&&m.work==after.allowances.work_spent-before.metrics.allowances.work_spent&&m.work<=policy.family.kernel.work.max_work&&after.allowances.work_spent<=after.allowances.work_limit);
  CHECK371(after.allowances.persistence_spent==before.metrics.allowances.persistence_spent&&after.loci==before.metrics.loci&&after.moves==before.metrics.moves&&after.starts==before.metrics.starts&&after.adoptions==before.metrics.adoptions&&after.next_rng==before.metrics.next_rng&&after.changed_parts==before.metrics.changed_parts&&after.new_contexts==before.metrics.new_contexts);
  CHECK371(!m.secondary.current&&m.secondary.peak<=m.secondary.limit&&m.secondary.scratch_peak<=m.secondary.peak&&!f.roles.context.current()&&!f.roles.scratch.current()&&!f.roles.scratch.scratch_current());
  CHECK371(m.search.work<=m.search_work&&m.source.work<=m.verification_work&&m.winner.work<=m.transfer_work);
  CHECK371(c.responses_ready<=c.plan_ready&&c.plan_ready<=c.requested&&(!(c.responses_ready||c.cache_capacity_bytes)||c.cache_payload_bytes<=c.cache_capacity_bytes)&&c.cache_capacity_bytes<=c.cache_charge_bytes);
  for(const auto n:{c.compile_work,c.prepare_work,c.selection_work,c.evaluation_work,c.encoding_work,c.application_work})CHECK371(n<=m.search_work);
  // Each is a live observation/subset, not an extra debit or return occupancy.
  CHECK371(c.cache_charge_bytes<=f.roles.context.limit()+f.roles.primary.limit()+f.roles.alternate.limit()+f.roles.scratch.limit());
  CHECK371(p.capture_work<=m.search_work&&p.lookup_work<=m.search_work&&p.capacity_bytes<=p.charge_bytes);
  if(c.responses_ready){CHECK371(c.classes==before.metrics.classes);++count.compact;}
  if(p.baseline_ready)CHECK371(p.requested&&!p.fallback&&p.baseline_classes==before.metrics.classes);
  if(p.fallback){CHECK371(p.requested&&!p.baseline_ready&&!p.sufficient_prunes);++count.fallback;}
  if(!p.last_valid)CHECK371(!p.last_lower_bound);
  if(p.last_valid&&p.last_exact)CHECK371(p.last_classes==before.metrics.classes);
  if(p.last_valid&&p.last_sufficient&&!p.last_exact)CHECK371(p.last_classes<before.metrics.classes);
  if(m.attempted){const auto history=t::summary(f.owner);CHECK371(history.attempts==before.queries.attempts+1&&history.work==t::plus(before.queries.work,m.work)&&history.last.before_work==before.metrics.allowances.work_spent&&history.last.after_work==after.allowances.work_spent);}
  if(m.finished){
    ++count.finished;CHECK371(r.outcome==rs_scaffold_outcome::complete||r.outcome==rs_scaffold_outcome::retained_incomplete);CHECK371(m.retained&&m.source.completed&&m.source.score==before.metrics.score&&m.source.ua_score==before.metrics.ua);
    const auto truth=t::score(f.current(),f.input);CHECK371(after.score==truth.total&&after.ua==truth.ua&&m.summary.last.verified&&m.summary.last.rank_available);
    if(m.adopted)CHECK371(m.published&&after.score<before.metrics.score&&after.revision>before.metrics.revision&&m.winner.completed&&m.round.completed&&m.final.completed&&m.final.score==truth.total&&m.final.ua_score==truth.ua);
    else{CHECK371(!m.published);t::unchanged(f,before);}
    CHECK371(t::plus(s.bounds_completed,p.sufficient_prunes)<=s.dp_attempts&&p.sufficient_prunes<=s.pruned_prefixes&&s.exact_leaves_completed<=s.bounds_completed);
    if(m.summary.last.search_completed)CHECK371(m.summary.last.optimal&&after.score==exact_best);
  }else{
    ++count.unavailable;CHECK371(r.outcome==rs_scaffold_outcome::unavailable&&r.problem.code!=errc::none&&!m.adopted&&!m.published);t::unchanged(f,before);
    if(m.attempted)CHECK371(!m.summary.last.verified&&!m.summary.last.search_completed&&!m.summary.last.optimal&&!m.summary.last.rank_available);
  }
  count.partial=t::plus(count.partial,p.sufficient_prunes);return r;
}
void raw_four_states(){
  // Every internal coloring, all four root states, ambiguous masks and all
  // four fixed references. No public/compact response supplies expected rows.
  uint64_t rows{},closed{};
  for(unsigned mode:{0u,1u,3u})for(unsigned variant:{0u,1u,2u})for(unsigned p=0;p<6;++p){
    const auto tree=v::small_tree(variant);const t::data data{mode};const auto dynamic=q::states(tree,data,p,tree.root),all=q::brute(tree,data,p);
    for(unsigned state=0;state<4;++state)CHECK371(dynamic.state[state]==all.state[state]);
    for(unsigned ref=0;ref<4;++ref){CHECK371(app370::closed(all,ref)==t::plus(v::minimum(all),all.state[ref]!=v::minimum(all)));++closed;}++rows;
  }
  // Keep the completed independently proved nonmonotone-UA counterexample.
  app370::raw_colors_and_UA();CHECK371(rows==54&&closed==216);
  printf("App371 raw-four-state rows=54 reference_closures=216 internal_colorings_per_six_leaf_tree=1024\n");
}
void flat_controls(t::fixture& f,const t::finite& exact){
  // Legacy paused archives bind declared source rosters. These still-live
  // fixture sources supply the same complete ordered language as the owner.
  error e{};const auto* grammar=&f.builder;CHECK371(v::same_language(v::capture(*grammar),f.values()));
  memory_budget primary{64*q::mib},alternate{64*q::mib},domain{64*q::mib},query{64*q::mib},runtime{128*q::mib},io{64*q::mib};
  char directory[]="/tmp/ogi-app371-flat-XXXXXX";CHECK371(mkdtemp(directory));char path[256]{};CHECK371(snprintf(path,sizeof path,"%s/paused.search",directory)>0);
  {
    rs_conditional_chart_session search{};rs_conditional_chart_search_metrics begin{};CHECK371(grammar->begin_search(search,{.memory=&primary},alternate,domain,query,t::limits(),begin,e));
    auto m=begin.session;CHECK371(!m.search.compact.requested&&!m.search.pruning.requested&&m.phase==rs_chart_session_phase::paused);
    CHECK371(search.advance(1,m,e)&&m.phase==rs_chart_session_phase::paused&&m.prefixes_completed==1&&!m.search.compact.requested&&!m.search.pruning.requested);
    // Root-inclusive old flat counters have a completed six-class root and
    // completed prefix passes. No new compact field replaces their meaning.
    CHECK371(m.search.bound_classes_completed==t::times(exact.classes,t::plus(m.search.bounds_completed,1)));
    rs_conditional_chart_persistence_metrics persisted{};rs_chart_persistence_limits p{};p.work.max_work=q::work;
    CHECK371(search.checkpoint(path,io,p,persisted,e)&&persisted.completed&&persisted.published&&!io.current());
    sampling_executor pool{};sampling_batch_options options{};options.memory=&runtime;options.workers=2;options.aggregate_owned_bytes=512*q::mib;CHECK371(pool.initialize(2,options,e));
    unsigned calls{};
    while(m.phase==rs_chart_session_phase::paused){rs_chart_execution_metrics x{};CHECK371(++calls<=32&&search.advance_parallel(64,pool,{.max_lanes=2},m,x,e));CHECK371(x.completed&&x.succeeded+x.failed==x.submitted);if(x.submitted)CHECK371(x.joined&&x.drained);CHECK371(!m.search.compact.requested&&!m.search.pruning.requested);}
    CHECK371(m.search.completed&&m.search.optimal&&m.search.upper_bound==exact.best&&m.search.bounds_completed==m.search.dp_attempts&&m.search.bound_classes_completed==t::times(exact.classes,t::plus(m.search.bounds_completed,1)));
    rs_fold point{};CHECK371(search.finish(point,m,e));const auto tree=v::old::read_tree(point);const auto truth=t::score(tree,f.input);CHECK371(truth.total==exact.best);search.reset();t::verify(point,tree,f.input);v::retire(point);++count.flat;
  }
  CHECK371(!primary.current()&&!alternate.current()&&!domain.current()&&!query.current()&&!runtime.current()&&!io.current()&&!unlink(path)&&!rmdir(directory));
}
result positive(unsigned mode,unsigned shift,uint64_t tile,bool controls){
  t::fixture f{};f.setup(mode,shift);const t::finite exact{f};
  if(controls){exact.public_controls(f);if(!mode&&!shift)flat_controls(f,exact);}
  const auto before=t::capture(f);error e{};rs_fold old_output{};rs_local_domain_metrics alias{};CHECK371(f.owner.finish(old_output,alias,e));const auto old_basis=t::basis(f.owner);f.retire_inputs();
  const auto r=invoke(f,t::limits(q::work,tile));const auto& s=r.m.search.search;const auto& c=s.compact;const auto& p=s.pruning;
  CHECK371(r.m.finished&&r.m.summary.last.search_completed&&r.m.summary.last.optimal&&t::inspect(f.owner).score==exact.best);
  if(exact.best<exact.seed){CHECK371(r.m.adopted&&c.requested&&c.plan_ready&&c.responses_ready&&c.fixed_roots&&c.transfer_paths&&c.unary_nodes&&c.live_nodes&&c.live_arcs&&c.fixed_node_class_cells&&c.basis_node_class_cells&&c.live_node_class_cells&&c.cache_payload_bytes);}
  else{CHECK371(!r.m.adopted&&!r.m.published);t::unchanged(f,before);}
  if(!mode&&!shift){CHECK371(exact.B==147&&exact.best==189&&p.baseline_ready&&!p.fallback);}
  // Full bound and sufficient partial tags remain disjoint. Tile granularity
  // is observed through completed class visits, never an invented leaf credit.
  CHECK371(s.exact_leaves_completed<=s.bounds_completed&&p.sufficient_prunes<=s.pruned_prefixes);
  if(r.m.adopted){rs_local_query_metrics denied{};const auto W=t::inspect(f.owner).allowances.work_spent;CHECK371(f.owner.query_and_adopt(old_basis,t::limits(),denied,e)==rs_scaffold_outcome::unavailable&&denied.stale&&!denied.attempted&&!denied.work&&t::inspect(f.owner).allowances.work_spent==W);++count.stale;}
  t::verify(old_output,before.carrier,f.input);v::retire(old_output);++count.aliases;
  printf("App371 compact-correct mode=%u ref_shift=%u tile=%llu coherent_words=25 exact_TOTAL=%llu UA=%llu strict_gain=%u partial_prunes=%llu\n",mode,shift,(unsigned long long)tile,(unsigned long long)t::inspect(f.owner).score,(unsigned long long)t::inspect(f.owner).ua,unsigned(r.m.adopted),(unsigned long long)p.sufficient_prunes);
  f.drain();return r;
}
void fresh_restore(){
  char directory[]="/tmp/ogi-app371-owned-XXXXXX";CHECK371(mkdtemp(directory));char archive[256]{};CHECK371(snprintf(archive,sizeof archive,"%s/initial.local",directory)>0);
  t::fixture f{};f.setup();f.retire_inputs();const auto saved_model=t::capture(f);const auto old_basis=t::basis(f.owner);
  memory_budget writer{64*q::mib},raw{64*q::mib},fold{64*q::mib},scratch{64*q::mib},io{64*q::mib};rs_checkpoint_budgets budgets{&writer,&raw,&fold,&scratch};rs_chart_persistence_limits policy{};policy.work.max_work=q::work;policy.max_bytes=64*q::mib;policy.max_record_bytes=64*q::mib;error e{};rs_local_domain_persistence_metrics saved{};
  CHECK371(f.owner.checkpoint(archive,budgets,io,policy,saved,e)&&saved.completed&&saved.published);const auto first=invoke(f);CHECK371(first.m.finished&&first.m.adopted&&first.m.search.search.compact.responses_ready);
  f.owner.reset();CHECK371(f.roles.empty()&&!f.backing.current());uint64_t extra{};rs_local_domain_persistence_metrics restored{};
  CHECK371(f.owner.restore(archive,f.roles.budgets(),f.roles.output(),budgets,io,policy,extra,restored,e)&&restored.completed&&restored.restored&&extra==restored.work);t::unchanged(f,saved_model);
  const auto fresh=t::basis(f.owner);CHECK371(fresh.generation!=old_basis.generation);rs_local_query_metrics denied{};CHECK371(f.owner.query_and_adopt(old_basis,t::limits(),denied,e)==rs_scaffold_outcome::unavailable&&denied.stale&&!denied.work&&!denied.attempted);++count.stale;
  const auto again=invoke(f);CHECK371(again.m.finished&&again.m.adopted&&again.m.search.search.compact.responses_ready&&again.m.search.search.compact.prepare_work&&again.m.search.search.pruning.capture_work&&t::inspect(f.owner).score==189);f.drain();
  CHECK371(!writer.current()&&!raw.current()&&!fold.current()&&!scratch.current()&&!io.current()&&!unlink(archive)&&!rmdir(directory));
}
bool resource_stop(const result& r){return r.problem.code==errc::resource_limit||r.m.search.search.stop_error.code==errc::resource_limit;}
void budget_and_gate_failures(const result& normal){
  uint64_t work_stops{};const uint64_t caps[]{1,normal.m.work/3,normal.m.work-1};
  for(const auto cap:caps){t::fixture f{};f.setup();f.retire_inputs();const auto b=t::capture(f);const auto r=invoke(f,t::limits(cap?cap:1));CHECK371(!r.m.search.search.pruning.fallback);if(!r.m.finished||!r.m.summary.last.search_completed){CHECK371(resource_stop(r));++work_stops;if(!r.m.adopted)t::unchanged(f,b);}f.drain();}
  CHECK371(work_stops);count.work_stops+=work_stops;
  for(unsigned kind=0;kind<3;++kind){t::fixture f{};f.setup();f.retire_inputs();fault::control control{};ogi::stop_source stop{};
    if(kind==0){CHECK371(stop.request_stop());}
    if(kind==1)control.change_ua_score=normal.observation.scores;
    if(kind==2){control.cancel_score=normal.observation.scores;control.cancellation=&stop;}
    const auto r=invoke(f,t::limits(),control,stop.get_token());CHECK371(!r.m.finished&&!r.m.adopted&&!r.m.published&&!r.m.search.search.pruning.fallback);if(kind!=1){CHECK371(stop.stop_requested()&&r.m.cancelled);++count.cancellations;}f.drain();
  }
  // Small per-query allowance:128 units, on an ordinarily admitted epoch.
  // No UINT64_MAX live allowance or work/persistence refill is manufactured.
  t::fixture f{};f.setup();f.retire_inputs();error e{};rs_fold old{};rs_local_domain_metrics oldm{};const auto tree=f.current();CHECK371(f.owner.finish(old,oldm,e));
  const auto r=invoke(f,t::limits(128));CHECK371(!r.m.finished&&!r.m.adopted&&!r.m.published&&!r.m.search.search.pruning.fallback);f.owner.reset();t::verify(old,tree,f.input);v::retire(old);CHECK371(f.roles.empty()&&!f.backing.current());++count.aliases;
  CHECK371(t::plus(q::none-7,7)==q::none&&8>q::none-(q::none-7));
}
void allocations(const result& normal){
  const auto& c=normal.m.search.search.compact;const auto& p=normal.m.search.search.pruning;CHECK371(c.responses_ready&&p.baseline_ready&&normal.observation.allocations);
  const auto n=normal.observation.allocations<fault::event_limit?normal.observation.allocations:fault::event_limit;
  uint64_t tried[36]{},tried_count{},mandatory{},optional{};
  auto attempt=[&](uint64_t ordinal){for(uint64_t i=0;i<tried_count;++i)if(tried[i]==ordinal)return;CHECK371(ordinal&&ordinal<=n&&tried_count<36);tried[tried_count++]=ordinal;
    t::fixture f{};f.setup();f.retire_inputs();const auto before=t::capture(f);fault::control injection{};injection.fail_allocation=ordinal;const auto r=invoke(f,t::limits(),injection);const auto& s=r.m.search.search;
    CHECK371(r.observation.allocation_hit);++count.allocations;
    if(s.pruning.fallback){CHECK371(r.m.finished&&r.m.summary.last.search_completed&&s.compact.requested&&s.compact.plan_ready&&s.compact.responses_ready&&!s.pruning.baseline_ready&&!s.pruning.sufficient_prunes&&t::inspect(f.owner).score==189);++optional;}
    else if(s.compact.requested&&!s.compact.responses_ready){CHECK371(resource_stop(r)&&!r.m.adopted&&!r.m.published);t::unchanged(f,before);++mandatory;}
    printf("App371 allocation ordinal=%llu observed_bytes=%llu compact_mandatory_resource=%u optional_baseline_fallback=%u\n",(unsigned long long)ordinal,(unsigned long long)normal.observation.bytes[ordinal-1],unsigned(s.compact.requested&&!s.compact.responses_ready),unsigned(s.pruning.fallback));f.drain();
  };
  // At most36 actual one-shot refusals (the completed App370 safety bound).
  // Select using observed public capacities and actual sizes; never infer an
  // internal allocation site. Stop sampling once both behaviors are observed.
  const uint64_t targets[]{p.charge_bytes,p.capacity_bytes,c.cache_charge_bytes,c.geometry_capacity_bytes,c.live_plane_capacity_bytes,c.preparation_scratch_peak_bytes};
  uint64_t sizes[6]{},used{};
  for(unsigned target_index=0;target_index<6&&!(mandatory&&optional);++target_index){const auto target=targets[target_index];if(!target)continue;uint64_t distance=q::none,bytes{};
    for(uint64_t i=0;i<n;++i){const auto x=normal.observation.bytes[i];const auto d=x>target?x-target:target-x;if(d<distance){distance=d;bytes=x;}}
    bool seen{};for(uint64_t i=0;i<used;++i)seen=seen||sizes[i]==bytes;if(seen)continue;sizes[used++]=bytes;
    uint64_t ordinals[fault::event_limit]{},matches{};for(uint64_t i=0;i<n;++i)if(normal.observation.bytes[i]==bytes)ordinals[matches++]=i+1;
    const auto cap=target_index<2?uint64_t{8}:uint64_t{4};const auto samples=matches<cap?matches:cap;
    for(uint64_t i=0;i<samples&&!(mandatory&&optional);++i){const auto at=samples==1?0:i*(matches-1)/(samples-1);attempt(ordinals[at]);}
  }
  for(const auto ordinal:{uint64_t{1},uint64_t{2},n})attempt(ordinal);
  CHECK371(mandatory&&optional);printf("App371 allocation-census actual_refusal_queries=%llu safety_event_capacity=4096 max_refusal_queries=36 mandatory_compact=%llu optional_baseline=%llu\n",(unsigned long long)tried_count,(unsigned long long)mandatory,(unsigned long long)optional);
}
}
int main(int argc,char** argv){
  const bool failures=argc==2&&!strcmp(argv[1],"--failures");CHECK371(argc==1||failures);
  if(failures){t::phase="public-observed-baseline";t::fixture f{};f.setup();f.retire_inputs();const auto normal=invoke(f);CHECK371(normal.m.finished&&normal.m.adopted&&normal.m.search.search.compact.responses_ready&&normal.observation.scores>=3);f.drain();
    t::phase="bounded-work-and-whole-gate-rollback";budget_and_gate_failures(normal);t::phase="mandatory-compact-vs-optional-baseline-allocation";allocations(normal);}
  else{t::phase="independent-four-state-reference-ambiguous-UA";raw_four_states();t::phase="sparse-PLAN-fixed-chains-and-shared-live-choices";positive(0,0,1,true);positive(0,0,4,false);
    t::phase="same-raw-masks-all-four-reference-sessions";for(unsigned shift=1;shift<4;++shift)positive(0,shift,1,true);
    t::phase="strict-TOTAL-tie-no-adoption";positive(1,0,1,false);t::phase="fresh-restore-rebuild-and-process-generation";fresh_restore();}
  printf("App371 CHECKS_PASS queries=%llu finished=%llu unavailable=%llu compact_ready=%llu optional_fallbacks=%llu partial_prunes=%llu allocation_queries=%llu work_stops=%llu cancellations=%llu stale=%llu flat_controls=%llu alias_checks=%llu\n",(unsigned long long)count.queries,(unsigned long long)count.finished,(unsigned long long)count.unavailable,(unsigned long long)count.compact,(unsigned long long)count.fallback,(unsigned long long)count.partial,(unsigned long long)count.allocations,(unsigned long long)count.work_stops,(unsigned long long)count.cancellations,(unsigned long long)count.stale,(unsigned long long)count.flat,(unsigned long long)count.aliases);
}
