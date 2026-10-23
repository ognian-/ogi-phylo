#include "collect_all_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace ac=all_collect_test;
namespace ct=collect_test;
namespace {
int failures{};
void check(bool good,int line){if(!good){fprintf(stderr,"ALL rounds science assertion at %d\n",line);++failures;}}
#define CHECK(x) check(bool(x),__LINE__)
#define REQUIRE(x) do{if(!(x)){check(false,__LINE__);return;}}while(false)

// Hand-encode the independent25-role ALL graph as an ALREADY optimal source.
// No prior production optimizer invocation or native output builds this input.
bool optimal_source(graph& g,memory_budget& memory,error& e){
  const auto p=ac::prefix(6);
  if(!g.initialize({.nodes=25,.edges=46,.mutations=28,.alleles=28,.strings=16,.samples=5},
                  {.memory=&memory},e))return false;
  memcpy(&g.strings[0],"AAAref",6);memcpy(&g.strings[8],"abcde",5);
  g.reference_sequence={0,3};g.reference_id={3,3};
  for(unsigned i=0;i<5;++i)g.samples[i]={8+i,1};
  for(unsigned n=0;n<25;++n){auto& node=g.nodes[n];node.source_id=int64_t(9900+37*n);
    if(ac::roles[n].name){const auto sample=uint64_t(ac::roles[n].name-'a');
      node.samples_begin=sample;node.sample_count=1;node.compat_sample_present=true;node.compat_sample=g.samples[sample];}}
  uint64_t at{};
  for(unsigned i=0;i<46;++i){const auto& a=p.edges[i];uint64_t clade{};
    for(auto part:ac::roles[a.parent].parts)if(part&&ac::less(part,ac::mask(a.child)))++clade;
    auto& edge=g.edges[i];edge={.source_id=int64_t(17000+19*i),.parent=a.parent,.child=a.child,
      .clade=clade,.mutation_begin=at,.weight=a.weight};
    for(unsigned site=0;site<3;++site){const auto parent=ac::roles[a.parent].states[site],child=ac::roles[a.child].states[site];
      if(parent==child)continue;
      g.mutations[at]={.position=int32_t(site+1),.parent=parent,.reference=0,.has_reference=true,.alleles_begin=at,.allele_count=1};
      g.alleles[at++]=child;++edge.mutation_count;}}
  return at==28&&finalize_graph(g,{.memory=&memory},e);
}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){
  larch3::object_handle source{};larch3::resident_merger_begin_report b{};
  return w.load("source",path,source,e)&&w.begin_merger("builder",source,h,b,e)&&b.base_added&&w.drop_graph(source,e);
}
struct work_totals{uint64_t allocations{},copies{};};
work_totals temporary(const larch3::resident_merger_collect_all_report& r){
  work_totals out{};const auto account=[&](const larch3::resident_spr_budget& b){out.allocations+=b.allocations;out.copies+=b.tracked_copy_bytes;};
  account(r.source_budget);account(r.controller);for(size_t i=0;i<r.count;++i){account(r.working[i]);account(r.assigned[i]);}return out;
}
void report_science(const larch3::resident_merger_collect_rounds_report& r,
                    const larch3::workspace_options& o,uint64_t held,bool optimal,uint64_t max_rounds,uint64_t patience,size_t count){
  // Literal CURRENT world costs are5 before the first raw-DAG round and2
  // afterwards. Fresh baseline Fitch4 is NOT the first patience objective.
  const uint64_t stop_at=optimal?patience+1:patience+2,rounds=max_rounds<stop_at?max_rounds:stop_at;
  const bool stopped=max_rounds>=stop_at;
  const uint64_t alternatives=optimal?0:6*count,baselines=rounds*count;
  const uint64_t inputs=1+baselines+alternatives,source_nodes=(optimal?25:11)+10*(inputs-1),
    source_edges=(optimal?46:12)+9*(inputs-1),reservation=held+o.output_bytes+o.controller_bytes+count*(o.working_bytes+o.output_bytes);
  CHECK(r.attempted&&r.completed&&!r.cancelled&&r.problem==errc::none&&r.objective_observed&&
    r.sample_seed==1979&&r.start==12&&r.count==count&&r.radius==3&&r.pair_cap==28&&
    r.max_rounds==max_rounds&&r.patience==patience&&r.attempted_rounds==rounds&&r.completed_rounds==rounds&&
    r.patience_triggered==stopped&&r.round_limit_reached==!stopped&&
    r.observed_pre_round_objective==(optimal||rounds>1?2u:5u)&&
    r.best_observed_objective==(optimal||rounds>1?2u:5u)&&
    r.idle_rounds==(optimal?rounds-1:rounds>1?rounds-2:0)&&
    r.public_add_attempts==baselines+alternatives&&r.baseline_added==baselines&&r.alternatives_added==alternatives&&
    r.replay_batches_attempted==(optimal?0u:6u)&&r.replay_batches_verified==(optimal?0u:6u)&&
    r.replay_batches_completed==(optimal?0u:6u)&&r.reserved_bytes==reservation&&
    r.caller_report_bytes==sizeof(r)&&r.before.nodes==(optimal?25u:11u)&&r.before.edges==(optimal?46u:12u)&&
    r.status.nodes==25&&r.status.edges==46&&r.status.phase==larch3::merger_phase::ready&&!r.status.retained.dirty);
  uint64_t allocations{},copies{},rounds_ns{};
  for(uint64_t k=0;k<rounds;++k){const auto& t=r.rounds[k];const bool first=!optimal&&!k;
    const auto objective=first?5u:2u;
    CHECK(t.round==k&&t.start==12+k*count&&t.attempted&&t.completed&&!t.cancelled&&t.problem==errc::none&&
      t.objective_observed&&t.observed_pre_round_objective==objective&&t.best_observed_objective==objective&&
      t.idle_rounds==(optimal?k:k>0?k-1:0)&&t.baseline_added==count&&t.alternatives_added==(first?6*count:0)&&
      t.public_add_attempts==count+(first?6*count:0)&&t.pairs==28*count&&t.scored_pairs==20*count&&
      t.query_count==21*count&&t.ranked_moves==(first?6*count:0)&&t.reserved_bytes==reservation);
    allocations+=t.temporary_allocations;copies+=t.temporary_tracked_copy_bytes;rounds_ns+=t.total_ns;
  }
  for(uint64_t k=rounds;k<4;++k)CHECK(!r.rounds[k].attempted&&!r.rounds[k].completed&&!r.rounds[k].objective_observed&&
    !r.rounds[k].public_add_attempts&&!r.rounds[k].reserved_bytes&&!r.rounds[k].temporary_allocations);
  CHECK(r.temporary_allocations==allocations&&r.temporary_tracked_copy_bytes==copies&&r.rounds_ns==rounds_ns&&r.total_ns>=r.rounds_ns);
  // Only actual LAST is copied. Retired private histories sum ONCE per round;
  // cumulative MERGE is observed ONCE and reservations are MAX, not rounds×MAX.
  const auto& last=r.last;const auto& trace=r.rounds[rounds-1];const bool first=!optimal&&rounds==1;
  const auto totals=temporary(last);const auto used=o.workers<count?o.workers:count;
  CHECK(last.completed&&last.sample_seed==1979&&last.start==12+(rounds-1)*count&&last.count==count&&
    last.phase.sample_seed==1979&&!last.phase.max_moves&&!last.phase.published&&
    last.phase.preparation.minimum_mutations==(first?5u:2u)&&
    last.initial.nodes==(first?11u:25u)&&last.initial.edges==(first?12u:46u)&&last.initial.mutations==(first?11u:28u)&&
    last.baseline_added==count&&last.alternatives_added==(first?6*count:0)&&last.phase.search.succeeded==count&&
    last.phase.search.workers_used==used&&last.reserved_bytes==reservation&&last.total_ns==trace.total_ns&&
    trace.temporary_allocations==totals.allocations&&trace.temporary_tracked_copy_bytes==totals.copies&&
    !last.source_budget.current_bytes&&!last.controller.current_bytes);
  for(size_t i=0;i<count;++i){const auto& j=last.phase.jobs[i];const auto& s=j.search;const auto& b=last.baseline[i];
    CHECK(j.id==12+(rounds-1)*count+i&&j.initialized&&s.complete&&s.baseline_score==(first?4u:2u)&&!s.baseline_ua_score&&
      s.pairs==28&&s.scored_pairs==20&&s.invalid_pairs==8&&s.query_count==21&&s.profitable_pairs==(first?6u:0u)&&
      s.ties==(first?14u:4u)&&s.worse==(first?0u:16u)&&s.ranked_moves==(first?6u:0u)&&
      b.attempted&&b.verified&&b.add_attempted&&b.added&&b.score==(first?4u:2u)&&!b.ua_score&&
      b.compact_mutations==(first?5u:2u)&&b.nodes==10&&b.edges==9&&b.mutations==(first?4u:2u)&&
      j.working.node_slots==(first?36u:30u)&&j.working.edge_slots==(first?113u:89u)&&
      !j.working.trial_committed&&j.working.trial_rolled_back==(first?26u:20u)&&
      !last.working[i].current_bytes&&!last.assigned[i].current_bytes&&
      last.working[i].limit_bytes==o.working_bytes&&last.assigned[i].limit_bytes==o.output_bytes&&
      !last.phase.views[i].selection.choice_groups&&!last.phase.views[i].selection.rng_draws);
  }
  if(first)CHECK(last.last.rank==5&&last.last.added==count&&last.last.jobs[0].selected.candidate_index==27&&
    r.observed_pre_round_objective==5&&last.baseline[0].score==4);
  else CHECK(!last.last.eligible&&!last.last.added&&!last.last.batch.started&&!last.phase.publication.started);
  CHECK(r.merge.graphs_added==inputs&&r.merge.source_nodes==source_nodes&&r.merge.source_edges==source_edges&&
    r.merge.duplicate_nodes==source_nodes-inputs-24&&r.merge.duplicate_edges==source_edges-46&&
    r.merge.add_calls==inputs&&r.merge.add_successes==inputs&&!r.merge.add_failures&&r.merge.snapshot_calls==rounds&&
    last.merge.graphs_added==r.merge.graphs_added&&last.merge.source_nodes==r.merge.source_nodes&&last.merge.source_edges==r.merge.source_edges);
}
void science(const char* path,bool optimal,storage_backend backing,uint32_t workers,size_t count,
             uint64_t max_rounds=4,uint64_t patience=1,bool full=false){
  auto options=larch3_test::options(backing,workers);memory_budget main{64*ac::mib},scratch{16*ac::mib};error e{};
  {larch3::workspace w{main,options};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::object_handle held[16]{};
    if(full)for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);REQUIRE(w.load(name,path,held[i],e));}
    const auto reserved=w.reserved_bytes(),current=main.current();larch3::resident_merger_collect_rounds_report r{};
    REQUIRE(w.collect_merger_all_rounds(h,1979,12,count,3,28,max_rounds,patience,r,e));
    report_science(r,options,reserved,optimal,max_rounds,patience,count);
    CHECK(w.object_count()==(full?16u:0u)&&w.reserved_bytes()==reserved&&main.current()==current);
    if(!optimal&&max_rounds==4&&patience==1){CHECK(r.completed_rounds==3&&r.observed_pre_round_objective==2&&r.idle_rounds==1);
      if(count==1)CHECK(r.merge.graphs_added==10&&r.merge.source_nodes==101&&r.merge.source_edges==93&&r.merge.duplicate_nodes==67&&r.merge.duplicate_edges==47);
      if(count==3)CHECK(r.merge.graphs_added==28&&r.merge.source_nodes==281&&r.merge.source_edges==255&&r.merge.duplicate_nodes==229&&r.merge.duplicate_edges==209);}
    if(full)REQUIRE(w.drop_graph(held[0],e));
    larch3::object_handle out{};larch3::resident_merger_prepared_publish_report pub{};
    REQUIRE(w.publish_merger_prepared("out",h,out,pub,e));const auto* g=w.graph_view(out,e);REQUIRE(g);
    CHECK(pub.common.merge.snapshot_calls==r.completed_rounds+1&&pub.common.merge.graphs_added==r.merge.graphs_added);
    fitch_test::frozen survivor{*g};
    if(full)for(unsigned i=1;i<16;++i)REQUIRE(w.drop_graph(held[i],e));
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));
    CHECK(!retired.released.current_bytes&&survivor.unchanged(*g));
    // This independently known source-free graph contains the unique stored2
    // world; no extra production DP/final-current measurement is requested.
    CHECK(validate_semantics(*g,{.memory=&scratch},e)&&ac::science(*g,ac::prefix(6)));
    REQUIRE(w.drop_graph(out,e));CHECK(!w.object_count());}
  CHECK(!main.current());
}
} // namespace
int main(){
  char directory[]="/tmp/ogi-all-rounds-science-XXXXXX";if(!mkdtemp(directory))return 1;char raw[256]{},optimal[256]{};
  snprintf(raw,sizeof raw,"%s/raw.pb",directory);snprintf(optimal,sizeof optimal,"%s/optimal.pb",directory);
  {memory_budget memory{32*ac::mib},writer{8*ac::mib};graph source{},best{};error e{};
    if(!ct::emit(source,{.memory=&memory},e)||!optimal_source(best,memory,e)||!save_native(source,raw,writer,e)||!save_native(best,optimal,writer,e))return 1;}
  science(raw,false,storage_backend::chain,1,1);
  science(raw,false,storage_backend::chain,1,3);
  science(raw,false,storage_backend::cdra,4,3);
  science(raw,false,storage_backend::cdra,4,1,4,1,true);
  science(raw,false,storage_backend::chain,1,1,1,1); // Observed5 even though imports create a stored2 world.
  science(raw,false,storage_backend::chain,1,1,3,1); // Patience wins the exact round-limit tie.
  science(raw,false,storage_backend::cdra,4,1,4,4); // Best reset, then idle1/2; explicit limit wins.
  science(optimal,true,storage_backend::cdra,4,1); // Already optimal observes2,2, still imports both baselines.
  CHECK(!unlink(raw)&&!unlink(optimal)&&!rmdir(directory));
  if(!failures)puts("ALL rounds true pre-current5/2/2, patience/reset/limits, physical histories and source-free P1/P4 science passed");
  return failures?1:0;
}
