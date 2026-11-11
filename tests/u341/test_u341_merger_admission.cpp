// Utility341 independent public-contract original. No production/private headers.
#include <ogi_phylo/larch3_workspace.hpp>
#include <ogi_phylo/save_native.hpp>
#include <ogi/new.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace L=ogi_phylo::larch3;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};
void check(bool good,int line,const char* name="") {
  if(!good){fprintf(stderr,"Utility341 merger %s:%d\n",name,line);++failures;}
}
#define CHECK(x) check(bool(x),__LINE__)
#define REQUIRE(x) do{if(!(x)){check(false,__LINE__);return;}}while(false)
struct charge{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
charge observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(charge a,charge b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
bool equal(L::object_handle a,L::object_handle b){return a.slot==b.slot&&a.generation==b.generation&&a.owner==b.owner;}
bool same_owner(const L::merger_stats& a,const L::merger_stats& b){
  return a.handle.generation==b.handle.generation&&a.handle.owner==b.handle.owner&&a.phase==b.phase&&
    a.nodes==b.nodes&&a.edges==b.edges&&a.problem==b.problem&&a.problem_offset==b.problem_offset&&
    a.retained.intent_count==b.retained.intent_count&&a.retained.matched_intents==b.retained.matched_intents&&
    a.retained.reconciled_prefix_nodes==b.retained.reconciled_prefix_nodes&&a.retained.dirty==b.retained.dirty&&
    a.merger.limit_bytes==b.merger.limit_bytes&&a.merger.current_bytes==b.merger.current_bytes&&
    a.merger.peak_bytes==b.merger.peak_bytes&&a.merger.allocations==b.merger.allocations&&
    a.merger.tracked_copy_bytes==b.merger.tracked_copy_bytes&&a.merger.scratch_peak_bytes==b.merger.scratch_peak_bytes;
}
L::workspace_options options(storage_backend backend=storage_backend::chain){
  L::workspace_options o{};o.storage=backend;o.workers=1;o.max_nodes=64;o.max_edges=128;
  o.aggregate_bytes=256*mib;o.controller_bytes=8*mib;o.merge_preparation_bytes=8*mib;
  o.seed_bytes=o.working_bytes=o.score_bytes=8*mib;o.merge_bytes=o.output_bytes=16*mib;
  o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;
}

// Heap-backed guards keep the large public reports off the native stack.
// Deliberately overlapping references are address-only admission probes. Both
// types are placement-constructed at naturally aligned addresses; constructing
// the second ends the overlapping first lifetime. The expired first view may
// only supply its address to admission, never a typed read or write. Snapshots
// read the live allocated byte storage. No invalid bool representation or
// unaligned typed lvalue is used.
template<class R,class Call> void error_report_alias(const char* name,Call call){
  constexpr size_t pad=64;
  const size_t bytes=sizeof(R)+2*pad+sizeof(error);
  auto* memory=static_cast<unsigned char*>(malloc(bytes));
  auto* saved=static_cast<unsigned char*>(malloc(bytes));
  if(!memory||!saved){check(false,__LINE__,name);free(memory);free(saved);return;}
  // Equal starts, strict containment, and a positive intersection at the final
  // naturally aligned word. Guards belong to the same allocated byte object.
  const size_t offsets[]{0,alignof(error),((sizeof(R)-1)/alignof(error))*alignof(error)};
  for(size_t offset:offsets){
    memset(memory,0xb7,bytes);auto* report=::new(static_cast<void*>(memory+pad)) R{};
    auto* err=::new(static_cast<void*>(memory+pad+offset)) error{errc::io,4321,"held diagnostic"};
    memcpy(saved,memory,bytes);
    check(!call(*report,*err)&&!memcmp(memory,saved,bytes),__LINE__,name);
  }
  free(saved);free(memory);
}

template<class R,class Output,class Call> void output_report_alias(const char* name,Call call){
  constexpr size_t pad=64;const size_t bytes=sizeof(R)+2*pad+sizeof(Output);
  auto* memory=static_cast<unsigned char*>(malloc(bytes));
  auto* saved=static_cast<unsigned char*>(malloc(bytes));
  if(!memory||!saved){check(false,__LINE__,name);free(memory);free(saved);return;}
  const size_t offsets[]{0,((sizeof(R)-1)/alignof(Output))*alignof(Output)};
  for(size_t offset:offsets){
    memset(memory,0x6d,bytes);auto* report=::new(static_cast<void*>(memory+pad)) R{};
    auto* output=::new(static_cast<void*>(memory+pad+offset)) Output{};
    memcpy(saved,memory,bytes);error e{};
    // A safe, separate diagnostic may change on this failure; the intersecting
    // result/report and all guard bytes are still preserved.
    check(!call(*output,*report,e)&&e.code!=errc::none&&!memcmp(memory,saved,bytes),__LINE__,name);
  }
  free(saved);free(memory);
}

template<class Report,class State,class Call> void state_aliases(const char* name,Call call){
  output_report_alias<Report,State>(name,[&](auto& s,auto& r,error& e){return call(s,r,e);});
  constexpr size_t state_bytes=sizeof(State)+128;
  auto* storage=static_cast<unsigned char*>(malloc(state_bytes));
  auto* state_before=static_cast<unsigned char*>(malloc(state_bytes));
  auto* report_storage=static_cast<unsigned char*>(malloc(sizeof(Report)));
  auto* report_before=static_cast<unsigned char*>(malloc(sizeof(Report)));
  if(!storage||!state_before||!report_storage||!report_before){
    check(false,__LINE__,name);free(storage);free(state_before);free(report_storage);free(report_before);return;
  }
  memset(storage,0xc3,state_bytes);
  auto* state=::new(static_cast<void*>(storage+64)) State{};
  auto* report=::new(static_cast<void*>(report_storage)) Report{};
  auto* e=::new(static_cast<void*>(storage+64)) error{errc::io,4321,"held diagnostic"};
  memcpy(state_before,storage,state_bytes);memcpy(report_before,report_storage,sizeof(Report));
  check(!call(*state,*report,*e)&&!memcmp(storage,state_before,state_bytes)&&
    !memcmp(report_storage,report_before,sizeof(Report)),__LINE__,name);
  free(report_before);free(report_storage);free(state_before);free(storage);
}

// Nine named admission bodies (the scalar automatic-begin overload forwards
// to counted begin). An empty public handle exercises the optional-owner-empty
// branch. It must not suppress the error/report gate. No opaque owner is forged.
void whole_family_unsafe_error(L::workspace& w,memory_budget& main,L::merger_handle h={}){
  L::automatic_run_options automatic{};L::automatic_run_state automatic_state{};
  L::random_round_options random_rounds{};L::random_run_options random{};L::random_run_state random_state{};
  const auto before=observe(main);
#define ALIAS(type,label,expression) error_report_alias<L::type>(label,[&](auto& r,error& e){return (expression);})
  ALIAS(resident_merger_auto_chunk_report,"auto-chunk",w.collect_merger_auto_chunk(h,2,1,automatic,automatic_state,r,e));
  ALIAS(resident_merger_auto_chunk_report,"auto-begin",w.begin_merger_automatic(h,2,automatic,r,e));
  ALIAS(resident_merger_auto_chunk_report,"auto-counted-begin",w.begin_merger_automatic(h,2,1,automatic,r,e));
  ALIAS(resident_merger_auto_chunk_report,"auto-step",w.step_merger_automatic(h,1,r,e));
  ALIAS(resident_merger_optimize_status_report,"auto-inspect",w.inspect_merger_automatic(h,r,e));
  ALIAS(resident_merger_random_rounds_report,"random-rounds",w.collect_merger_random_rounds(h,2,random_rounds,r,e));
  ALIAS(resident_merger_random_chunk_report,"random-chunk",w.collect_merger_random_chunk(h,2,random,random_state,r,e));
  ALIAS(resident_merger_random_chunk_report,"random-begin",w.begin_merger_random(h,2,random,r,e));
  ALIAS(resident_merger_random_chunk_report,"random-step",w.step_merger_random(h,1,r,e));
  ALIAS(resident_merger_random_status_report,"random-inspect",w.inspect_merger_random(h,r,e));
#undef ALIAS
  // Trimmed publication deliberately uses its separately documented policy;
  // it is not included in the shared report/error overload matrix above.
  output_report_alias<L::resident_merger_trimmed_publish_report,L::object_handle>("trimmed-result/report",
    [&](auto& out,auto& r,error& e){return w.publish_merger_trimmed("out",h,8*mib,out,r,e);});
  state_aliases<L::resident_merger_auto_chunk_report,L::automatic_run_state>("automatic-state",
    [&](auto& s,auto& r,error& e){return w.collect_merger_auto_chunk(h,2,1,automatic,s,r,e);});
  state_aliases<L::resident_merger_random_chunk_report,L::random_run_state>("random-state",
    [&](auto& s,auto& r,error& e){return w.collect_merger_random_chunk(h,2,random,s,r,e);});
  CHECK(same(before,observe(main)));
}

// A literal, mutation-free AAA tree: UA -> ((a,b),c). No production merger,
// optimizer, scorer, or sampler determines the expected graph.
bool emit_tree(graph& g,memory_budget& memory,error& e){
  const load_options o{.memory=&memory,.max_nodes=64,.max_edges=128};
  if(!g.initialize({.nodes=6,.edges=5,.strings=6,.samples=3},o,e))return false;
  constexpr char text[]="AAAabc";for(uint64_t i=0;i<6;++i)g.strings[i]=uint8_t(text[i]);g.reference_sequence={0,3};
  for(uint64_t n=0;n<6;++n){g.nodes[n].kind=!n?node_kind::ua:n<3?node_kind::inner:node_kind::leaf;
    if(n>=3){g.samples[n-3]={n,1};g.nodes[n].sample_count=1;g.nodes[n].samples_begin=n-3;
      g.nodes[n].compat_sample_present=true;g.nodes[n].compat_sample=g.samples[n-3];}}
  constexpr uint64_t p[]{0,1,1,2,2},c[]{1,2,5,3,4},clade[]{0,0,1,0,1};
  for(uint64_t i=0;i<5;++i)g.edges[i]={.parent=p[i],.child=c[i],.clade=clade[i],.weight=float(i+1)};
  return finalize_graph(g,o,e);
}
bool literal_tree(const graph& g){
  if(!g.finalized||g.nodes.size()!=6||g.edges.size()!=5||g.mutations.size()||g.alleles.size()||
    g.samples.size()!=3||g.reference_sequence.size!=3||g.reference_sequence.offset>g.strings.size()||
    3>g.strings.size()-g.reference_sequence.offset)return false;
  for(uint64_t i=0;i<3;++i)if(g.strings[g.reference_sequence.offset+i]!='A')return false;
  uint64_t leaves{},inner{},ua{};bool names[3]{};
  for(uint64_t n=0;n<6;++n){const auto& v=g.nodes[n];if(v.genome.count)return false;
    ua+=v.kind==node_kind::ua;inner+=v.kind==node_kind::inner;
    if(v.kind==node_kind::leaf){++leaves;if(v.sample_count!=1||v.samples_begin>=3)return false;
      const auto text=g.samples[v.samples_begin];if(text.size!=1||text.offset>=g.strings.size())return false;
      const auto ch=g.strings[text.offset];if(ch<'a'||ch>'c'||names[ch-'a'])return false;names[ch-'a']=true;}}
  if(leaves!=3||inner!=2||ua!=1)return false;
  // Positive edge weights and exact leaf partition certify the literal input
  // after duplicate complete imports, independent of native runtime IDs.
  uint64_t masks[6]{};for(uint64_t n=0;n<6;++n)if(g.nodes[n].kind==node_kind::leaf)
    masks[n]=uint64_t{1}<<(g.strings[g.samples[g.nodes[n].samples_begin].offset]-'a');
  for(uint64_t i=0;i<5;++i)if(g.edges[i].parent>=6||g.edges[i].child>=6)return false;
  for(unsigned pass=0;pass<6;++pass)for(uint64_t i=0;i<5;++i)masks[g.edges[i].parent]|=masks[g.edges[i].child];
  bool ab{},all{},edges[5]{};
  for(uint64_t i=0;i<5;++i){const auto& a=g.edges[i];const auto pm=masks[a.parent],cm=masks[a.child];
    unsigned which=5;
    if(g.nodes[a.parent].kind==node_kind::ua&&pm==7&&cm==7&&a.clade==0&&a.weight==1)which=0;
    else if(pm==7&&cm==3&&a.clade==0&&a.weight==2)which=1;
    else if(pm==7&&cm==4&&a.clade==1&&a.weight==3)which=2;
    else if(pm==3&&cm==1&&a.clade==0&&a.weight==4)which=3;
    else if(pm==3&&cm==2&&a.clade==1&&a.weight==5)which=4;
    if(which==5||edges[which]||a.mutation_count)return false;
    edges[which]=true;}
  for(uint64_t n=0;n<6;++n){ab|=g.nodes[n].kind==node_kind::inner&&masks[n]==3;all|=g.nodes[n].kind==node_kind::inner&&masks[n]==7;}
  return ab&&all;
}

L::random_run_options random_policy(){
  L::random_run_options p{};p.total_iterations=3;p.rounds.sample_seed=1979;p.rounds.move_seed=2718;
  p.rounds.source_bytes=p.rounds.tree_bytes=16*mib;p.rounds.max_alternatives=p.rounds.total_attempts=1;
  return p;
}
L::automatic_run_options automatic_policy(){
  L::automatic_run_options p{};p.total_iterations=3;auto& r=p.rounds;r.sample_seed=1979;r.patience=0;
  r.source_bytes=r.initial_tree_bytes=16*mib;r.selection.switch_after=~uint64_t{0};
  r.selection.selection_seed=1979;r.selection.radius=2;r.selection.pair_cap=64;
  r.radii.max_stages=1;r.radii.refresh_whole=true;r.radii.refresh_source_bytes=16*mib;
  r.radii.scoring.delta_ceiling=-1;r.radii.scoring.max_moves=1;r.radii.scoring.query_bytes=0;
  return p;
}
bool same_operation(const L::random_run_options& a,const L::random_run_options& b){
#define EQ(m) (a.m==b.m)
  return EQ(total_iterations)&&EQ(rounds.sample_seed)&&EQ(rounds.move_seed)&&EQ(rounds.max_iterations)&&EQ(rounds.patience)&&
    EQ(rounds.max_alternatives)&&EQ(rounds.total_attempts)&&EQ(rounds.source_bytes)&&EQ(rounds.tree_bytes)&&
    EQ(rounds.sampling_policy)&&EQ(rounds.sampling_domain)&&EQ(rounds.root_policy)&&
    EQ(rounds.materialization.lanes)&&EQ(rounds.materialization.work_bytes)&&EQ(rounds.materialization.output_bytes);
#undef EQ
}
bool same_operation(const L::automatic_run_options& a,const L::automatic_run_options& b){
#define EQ(m) (a.m==b.m)
  return EQ(total_iterations)&&EQ(rounds.sample_seed)&&EQ(rounds.max_iterations)&&EQ(rounds.patience)&&
    EQ(rounds.source_bytes)&&EQ(rounds.initial_tree_bytes)&&EQ(rounds.sampling_policy)&&EQ(rounds.sampling_domain)&&
    EQ(rounds.root_policy)&&EQ(rounds.move_policy)&&EQ(rounds.explicit_scan_lanes)&&EQ(rounds.explicit_scoring)&&
    EQ(rounds.selection.iteration)&&EQ(rounds.selection.switch_after)&&EQ(rounds.selection.min_leaves)&&
    EQ(rounds.selection.max_leaves)&&EQ(rounds.selection.selection_seed)&&EQ(rounds.selection.radius)&&EQ(rounds.selection.pair_cap)&&
    EQ(rounds.selection.novelty.novelty_penalty)&&EQ(rounds.selection.novelty.query_bytes)&&
    EQ(rounds.radii.max_stages)&&EQ(rounds.radii.refresh_whole)&&EQ(rounds.radii.refresh_seed)&&EQ(rounds.radii.refresh_source_bytes)&&
    EQ(rounds.radii.scoring.parsimony_coefficient)&&EQ(rounds.radii.scoring.novelty_coefficient)&&EQ(rounds.radii.scoring.delta_ceiling)&&
    EQ(rounds.radii.scoring.all_scored)&&EQ(rounds.radii.scoring.max_moves)&&EQ(rounds.radii.scoring.query_bytes)&&
    EQ(rounds.radii.scoring.scan_lanes)&&EQ(rounds.radii.scoring.evaluation_lanes)&&EQ(rounds.radii.scoring.evaluation_work_bytes)&&
    EQ(rounds.radii.scoring.evaluation_output_bytes)&&EQ(rounds.radii.scoring.cost_policy)&&
    EQ(drift.enabled)&&EQ(drift.every_step)&&EQ(drift.sample_seed)&&EQ(drift.objective_source_bytes)&&
    EQ(drift.walk.radius)&&EQ(drift.walk.pair_cap)&&EQ(drift.walk.max_steps)&&EQ(drift.walk.move_seed)&&
    EQ(drift.walk.accept_threshold)&&EQ(drift.walk.worsening_budget)&&EQ(drift.walk.selection)&&
    EQ(drift.walk.initial_temperature)&&EQ(drift.walk.cooling_rate)&&
    EQ(drift.fanout.radius)&&EQ(drift.fanout.pair_cap)&&EQ(drift.fanout.max_moves)&&EQ(drift.fanout.acceptance)&&
    EQ(drift.fanout.mode)&&EQ(drift.fanout.scoring)&&EQ(drift.materialization.lanes)&&EQ(drift.materialization.work_bytes)&&
    EQ(drift.materialization.output_bytes)&&EQ(drift.materialization.packet_pairs)&&EQ(drift.materialization.source_policy)&&
    EQ(drift.max_attempts)&&EQ(drift.fanout_radius)&&EQ(drift.mode);
#undef EQ
}
bool same_progress(const L::random_run_state& a,const L::random_run_state& b){
#define EQ(m) (a.m==b.m)
  return a.start==b.start&&a.merger.generation==b.merger.generation&&a.merger.owner==b.merger.owner&&
    same_operation(a.operation,b.operation)&&EQ(progress.initialized)&&EQ(progress.terminal)&&EQ(progress.failed)&&
    EQ(progress.objective_observed)&&EQ(progress.patience_triggered)&&EQ(progress.iteration_limit_reached)&&
    EQ(progress.next_iteration)&&EQ(progress.attempted_iterations)&&EQ(progress.completed_iterations)&&EQ(progress.mutation_revision)&&
    EQ(progress.attempted_pairs)&&EQ(progress.rejected_pairs)&&EQ(progress.generated)&&EQ(progress.alternatives_added)&&
    EQ(progress.baseline_added)&&EQ(progress.public_add_attempts)&&EQ(progress.initial_rng_state)&&EQ(progress.final_rng_state)&&
    EQ(progress.rng_draws)&&EQ(progress.observed_pre_iteration_objective)&&EQ(progress.best_observed_objective)&&EQ(progress.idle_iterations)&&
    EQ(progress.observed_sampled_edge_weight)&&EQ(progress.best_sampled_edge_weight)&&
    EQ(progress.observed_sampled_rf_sum)&&EQ(progress.best_sampled_rf_sum);
#undef EQ
}
bool same_progress(const L::automatic_run_state& a,const L::automatic_run_state& b){
#define EQ(m) (a.m==b.m)
  return a.start==b.start&&a.count==b.count&&a.merger.generation==b.merger.generation&&a.merger.owner==b.merger.owner&&
    same_operation(a.operation,b.operation)&&EQ(progress.initialized)&&EQ(progress.terminal)&&EQ(progress.failed)&&
    EQ(progress.objective_observed)&&EQ(progress.pending_resume)&&EQ(progress.patience_triggered)&&EQ(progress.iteration_limit_reached)&&
    EQ(progress.next_iteration)&&EQ(progress.best_observed_objective)&&EQ(progress.idle_iterations)&&EQ(progress.mutation_revision)&&
    EQ(progress.attempted_iterations)&&EQ(progress.completed_iterations)&&EQ(progress.public_add_attempts)&&
    EQ(progress.observed_sampled_edge_weight)&&EQ(progress.best_sampled_edge_weight)&&
    EQ(progress.observed_sampled_rf_sum)&&EQ(progress.best_sampled_rf_sum);
#undef EQ
}
template<class Report,class Call> void adjacent_status(const char* name,Call call){
  struct trailing{Report report{};error diagnostic{};unsigned char guard[32]{};} after{};
  struct leading{unsigned char guard[32]{};error diagnostic{};Report report{};} before{};
  static_assert(offsetof(trailing,diagnostic)==sizeof(Report));
  static_assert(offsetof(leading,report)==offsetof(leading,diagnostic)+sizeof(error));
  memset(after.guard,0xd4,sizeof(after.guard));memset(before.guard,0x49,sizeof(before.guard));
  // Both complete objects remain live. Their half-open intervals are disjoint;
  // even an exactly touching endpoint must not be classified as overlap.
  check(call(after.report,after.diagnostic)&&call(before.report,before.diagnostic),__LINE__,name);
  for(auto c:after.guard)CHECK(c==0xd4);
  for(auto c:before.guard)CHECK(c==0x49);
}
template<class Progress> void automatic_progress_diagnostic(const char* name,const Progress& p){
  fprintf(stderr,"  %s initialized=%d terminal=%d failed=%d pending_resume=%d next_iteration=%llu attempted_iterations=%llu completed_iterations=%llu patience_triggered=%d iteration_limit_reached=%d idle_iterations=%llu mutation_revision=%llu public_add_attempts=%llu\n",
    name,int(p.initialized),int(p.terminal),int(p.failed),int(p.pending_resume),
    static_cast<unsigned long long>(p.next_iteration),static_cast<unsigned long long>(p.attempted_iterations),
    static_cast<unsigned long long>(p.completed_iterations),int(p.patience_triggered),int(p.iteration_limit_reached),
    static_cast<unsigned long long>(p.idle_iterations),static_cast<unsigned long long>(p.mutation_revision),
    static_cast<unsigned long long>(p.public_add_attempts));
}
template<class Progress> void automatic_continuation_diagnostic(const char* name,storage_backend backend,
    const L::resident_merger_auto_chunk_report& r,const Progress& previous,const error& e){
  const char* storage=backend==storage_backend::chain?"chain":backend==storage_backend::cdra?"cdra":"other";
  fprintf(stderr,"Utility341 %s backend=%s actual_err=%u problem=%u problem_offset=%llu admitted=%d completed=%d cancelled=%d chunk_limit_reached=%d run_completed=%d resumed_previous=%d start=%llu first_iteration=%llu count=%llu total_iterations=%llu\n",
    name,storage,unsigned(e.code),unsigned(r.problem),static_cast<unsigned long long>(r.problem_offset),
    int(r.admitted),int(r.completed),int(r.cancelled),int(r.chunk_limit_reached),int(r.run_completed),int(r.resumed_previous),
    static_cast<unsigned long long>(r.start),static_cast<unsigned long long>(r.first_iteration),
    static_cast<unsigned long long>(r.count),static_cast<unsigned long long>(r.operation.total_iterations));
  automatic_progress_diagnostic("previous",previous);
  automatic_progress_diagnostic("before",r.before);
  automatic_progress_diagnostic("after",r.after);
}
void cursor_controls(L::workspace& w,L::merger_handle h,memory_budget& main,const graph& held,storage_backend backend){
  error e{};auto random=random_policy();L::random_run_state caller_random{};L::resident_merger_random_chunk_report rr{};
  REQUIRE(w.collect_merger_random_chunk(h,12,random,caller_random,rr,e));
  CHECK(rr.admitted&&rr.completed&&rr.after.next_iteration==1&&!rr.after.terminal);
  const auto random_previous=caller_random.progress;
  // Fully live operation aliases the previous caller-owned state.
  REQUIRE(w.collect_merger_random_chunk(h,12,caller_random.operation,caller_random,rr,e));
  CHECK(rr.resumed_previous&&rr.first_iteration==1&&rr.before.next_iteration==1&&rr.after.next_iteration==2&&
    rr.before.final_rng_state==random_previous.final_rng_state&&rr.work.initial_rng_state==random_previous.final_rng_state);
  rr.operation=random;REQUIRE(w.begin_merger_random(h,24,rr.operation,rr,e));
  CHECK(rr.admitted&&rr.completed&&rr.after.next_iteration==1&&rr.operation.total_iterations==3);
  L::resident_merger_random_status_report rs{},rs_after{};REQUIRE(w.inspect_merger_random(h,rs,e));
  CHECK(rs.initialized&&!rs.stale&&rs.ready&&rs.usable&&rs.state.start==24&&rs.state.progress.next_iteration==1);
  const auto saved_random=rs.state;const auto before_status=observe(main);
  adjacent_status<L::resident_merger_random_status_report>("random-touching",[&](auto& r,error& err){return w.inspect_merger_random(h,r,err);});
  REQUIRE(w.inspect_merger_random(rs.handle,rs,e));CHECK(same_progress(saved_random,rs.state)&&same(before_status,observe(main)));
  CHECK(!w.step_merger_random(h,0,rr,e)&&!rr.admitted);
  REQUIRE(w.inspect_merger_random(h,rs_after,e));CHECK(same_progress(saved_random,rs_after.state));
  // Owned step supplies its own state inside the owner: S/O is permitted.
  REQUIRE(w.step_merger_random(h,1,rr,e));CHECK(rr.completed&&rr.resumed_previous&&rr.after.next_iteration==2);
  L::resident_merger_random_rounds_report one{};one.operation=random.rounds;one.operation.patience=1;
  REQUIRE(w.collect_merger_random_rounds(h,36,one.operation,one,e));
  CHECK(one.completed&&one.completed_iterations==1&&one.operation.max_iterations==1&&literal_tree(held));
  auto fails=random;fails.rounds.source_bytes=1;
  CHECK(!w.begin_merger_random(h,40,fails,rr,e)&&rr.admitted&&rr.after.initialized&&rr.after.failed&&rr.after.terminal&&
    rr.after.attempted_iterations==1&&!rr.after.completed_iterations&&!rr.after.next_iteration&&!rr.after.public_add_attempts);
  REQUIRE(w.inspect_merger_random(h,rs,e));CHECK(rs.initialized&&rs.state.progress.failed&&rs.state.progress.terminal&&rs.ready&&rs.usable);

  auto automatic=automatic_policy();L::automatic_run_state caller_auto{};L::resident_merger_auto_chunk_report ar{};
  REQUIRE(w.collect_merger_auto_chunk(h,48,1,automatic,caller_auto,ar,e));
  CHECK(ar.admitted&&ar.completed&&ar.after.next_iteration==1);
  const auto auto_previous=caller_auto.progress;
  REQUIRE(w.collect_merger_auto_chunk(h,48,1,caller_auto.operation,caller_auto,ar,e));
  // Automatic resume denotes pending sampled-tree carry, not just a saved cursor.
  // The literal zero-mutation fixture and negative delta ceiling leave no carry.
  if(!(ar.resumed_previous==ar.before.pending_resume&&ar.before.pending_resume==auto_previous.pending_resume&&
      !ar.before.pending_resume&&!ar.after.pending_resume&&ar.first_iteration==1&&
      ar.before.next_iteration==auto_previous.next_iteration&&ar.before.next_iteration==1&&ar.after.next_iteration==2))
    automatic_continuation_diagnostic("automatic caller continuation",backend,ar,auto_previous,e);
  CHECK(ar.resumed_previous==ar.before.pending_resume&&ar.before.pending_resume==auto_previous.pending_resume&&
    !ar.before.pending_resume&&!ar.after.pending_resume&&ar.first_iteration==1&&
    ar.before.next_iteration==auto_previous.next_iteration&&ar.before.next_iteration==1&&ar.after.next_iteration==2);
  ar.operation=automatic;REQUIRE(w.begin_merger_automatic(h,60,1,ar.operation,ar,e));
  CHECK(ar.admitted&&ar.completed&&ar.after.next_iteration==1&&ar.count==1&&ar.operation.total_iterations==3);
  L::resident_merger_optimize_status_report as{},as_after{};REQUIRE(w.inspect_merger_automatic(h,as,e));
  CHECK(as.initialized&&!as.stale&&as.ready&&as.usable&&as.state.count==1&&as.state.start==60);
  const auto saved_auto=as.state;const auto before_auto_status=observe(main);
  adjacent_status<L::resident_merger_optimize_status_report>("automatic-touching",[&](auto& r,error& err){return w.inspect_merger_automatic(h,r,err);});
  REQUIRE(w.inspect_merger_automatic(as.handle,as,e));CHECK(same_progress(saved_auto,as.state)&&same(before_auto_status,observe(main)));
  CHECK(!w.step_merger_automatic(h,0,ar,e)&&!ar.admitted);
  REQUIRE(w.inspect_merger_automatic(h,as_after,e));CHECK(same_progress(saved_auto,as_after.state));
  REQUIRE(w.step_merger_automatic(h,1,ar,e));
  if(!(ar.completed&&ar.resumed_previous==ar.before.pending_resume&&ar.before.pending_resume==saved_auto.progress.pending_resume&&
      !ar.before.pending_resume&&!ar.after.pending_resume&&ar.first_iteration==1&&
      ar.before.next_iteration==saved_auto.progress.next_iteration&&ar.before.next_iteration==1&&
      ar.after.next_iteration==2&&literal_tree(held)))
    automatic_continuation_diagnostic("automatic owned step continuation",backend,ar,saved_auto.progress,e);
  CHECK(ar.completed&&ar.resumed_previous==ar.before.pending_resume&&ar.before.pending_resume==saved_auto.progress.pending_resume&&
    !ar.before.pending_resume&&!ar.after.pending_resume&&ar.first_iteration==1&&
    ar.before.next_iteration==saved_auto.progress.next_iteration&&ar.before.next_iteration==1&&
    ar.after.next_iteration==2&&literal_tree(held));
  // The scalar overload is the same COUNT1 contract.
  ar.operation=automatic;REQUIRE(w.begin_merger_automatic(h,72,ar.operation,ar,e));
  CHECK(ar.admitted&&ar.completed&&ar.count==1&&ar.after.next_iteration==1);
  CHECK(!ar.work.rounds.initial_source.current_bytes); // Temporary outer source has retired.
}

void real_owner(const char* path,storage_backend backend){
  auto o=options(backend);memory_budget main{32*mib},scratch{8*mib};error e{};
  {
    L::workspace w{main,o};L::object_handle base{},donor{};L::merger_handle h{};L::resident_merger_begin_report begin{};
    REQUIRE(w.load("base",path,base,e)&&w.load("donor",path,donor,e)&&w.begin_merger("builder",base,h,begin,e));
    REQUIRE(w.drop_graph(base,e));
    CHECK(begin.initialized&&begin.base_added&&begin.status.nodes==6&&begin.status.edges==5);
    L::resident_merger_prepared_add_report add{};add.inputs[0].source=donor;
    // The source handle is typed storage inside the very report being reset.
    REQUIRE(w.add_merger_prepared(h,&add.inputs[0].source,1,add,e));
    CHECK(add.count==1&&add.added==1&&add.unique_sources==1&&equal(add.inputs[0].source,donor)&&!add.controller.current_bytes);
    for(const auto& row:add.preparations)CHECK(!row.memory.current_bytes);
    REQUIRE(w.drop_graph(donor,e));
    L::merger_stats held{},after{};REQUIRE(w.inspect_merger(h,held,e));
    REQUIRE(w.inspect_merger(held.handle,held,e));CHECK(held.nodes==6&&held.edges==5&&held.phase==L::merger_phase::ready);

    whole_family_unsafe_error(w,main,h);
    REQUIRE(w.inspect_merger(h,after,e));CHECK(same_owner(held,after));

    L::resident_merger_publish_report first{};L::object_handle out{99,777,nullptr};
    REQUIRE(w.publish_merger("first",h,out,first,e));const auto* published=w.graph_view(out,e);REQUIRE(published);
    CHECK(first.published&&first.output_nodes==6&&first.output_edges==5&&literal_tree(*published));
    L::resident_merger_prepared_publish_report copy{};L::object_handle out2{};
    REQUIRE(w.publish_merger_prepared("second",h,out2,copy,e));CHECK(copy.common.published&&literal_tree(*w.graph_view(out2,e)));

    cursor_controls(w,h,main,*published,backend);
    L::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));
    CHECK(!retired.released.current_bytes&&retired.status.merger.current_bytes&&literal_tree(*published)&&
      validate_semantics(*published,{.memory=&scratch},e));
    CHECK(!w.inspect_merger(h,after,e));L::workspace_snapshot inventory{};REQUIRE(w.list_objects(inventory,e));
    CHECK(!inventory.has_merger&&inventory.graph_count==2);
    w.clear();
  }
  CHECK(!main.current()&&!scratch.current());
}

void partial_and_late_refusal(const char* path){
  for(unsigned mode=0;mode<2;++mode){
    auto o=options();if(mode==0)o.merge_bytes=1;else o.output_bytes=1;
    memory_budget main{32*mib};error e{};
    {
      L::workspace w{main,o};L::object_handle source{};REQUIRE(w.load("source",path,source,e));
      const auto initial=main.current();L::merger_handle h{777,nullptr};L::resident_merger_begin_report r{};
      if(mode==0){
        CHECK(!w.begin_merger("builder",source,h,r,e)&&e.code==errc::resource_limit&&h.generation==777&&!h.owner&&
          !r.base_added&&!r.status.merger.current_bytes&&main.current()==initial);
        L::workspace_snapshot inventory{};REQUIRE(w.list_objects(inventory,e));CHECK(!inventory.has_merger);
      }else{
        REQUIRE(w.begin_merger("builder",source,h,r,e)&&w.drop_graph(source,e));
        L::merger_stats before{},after{};REQUIRE(w.inspect_merger(h,before,e));
        L::object_handle out{99,777,nullptr};const auto sentinel=out;L::resident_merger_publish_report report{};
        CHECK(!w.publish_merger("too_small",h,out,report,e)&&e.code==errc::resource_limit&&equal(out,sentinel)&&
          !report.published&&!report.output.current_bytes);
        REQUIRE(w.inspect_merger(h,after,e));CHECK(after.phase==L::merger_phase::ready&&before.nodes==after.nodes&&before.edges==after.edges);
        L::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes);
      }
      w.clear();
    }
    CHECK(!main.current());
  }
}
} // namespace

int main(){
  memory_budget admission_memory{32*mib};
  {L::workspace w{admission_memory,options()};whole_family_unsafe_error(w,admission_memory);w.clear();}
  CHECK(!admission_memory.current());
  char directory[]="/tmp/ogi-u341-merger-XXXXXX";if(!mkdtemp(directory))return 1;
  char path[512]{};snprintf(path,sizeof(path),"%s/tree.pb",directory);
  memory_budget graph_memory{8*mib},writer{8*mib};graph g{};error e{};
  if(!emit_tree(g,graph_memory,e)||!save_native(g,path,writer,e)){fprintf(stderr,"Utility341 fixture construction failed\n");return 1;}
  CHECK(literal_tree(g));real_owner(path,storage_backend::chain);real_owner(path,storage_backend::cdra);
  partial_and_late_refusal(path);CHECK(!unlink(path)&&!rmdir(directory));
  if(!failures)puts("Utility341 merger public admission/lifetime originals passed");
  return failures?1:0;
}
