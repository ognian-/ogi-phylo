// C331 independent complete evaluation/materialization consumer original.
// Only completed C330 fixture/public-contract evidence was consulted.
#include "owner_bank_fixture.hpp"
using namespace ogi_phylo;
namespace ob=owner_bank_test;
namespace fc=final_context_test;
namespace wr=weighted_radii_test;
namespace {
constexpr uint64_t indices[]{16,23,32,39,48,55};
constexpr uint64_t sources[]{4,5,6,7,8,9},destinations[]{5,4,7,6,9,8};
larch3::automatic_round_options evaluation(unsigned lanes){
  auto p=ob::rounds(1,lanes);p.sampling_policy=minimum_sampling_policy::full_minimum_trees;
  p.selection.switch_after=__UINT64_MAX__;p.radii.max_stages=1;p.radii.refresh_whole=false;
  // Serial control has the same six novelty queries and strict K4 choice.
  p.radii.scoring.novelty_coefficient=-1;p.radii.scoring.query_bytes=16*ob::mib;return p;
}
void exact_published(larch3::workspace& w,const ob::inputs& h,const fc::model& expected,
                     const char* directory,unsigned sequence,error& e){
  larch3::object_handle owned{},restored{};OB_REQUIRE(ob::publish(w,h,owned,e));
  memory_budget scratch{16*ob::mib},writer{8*ob::mib};const auto* g=w.graph_view(owned,e);OB_REQUIRE(g);
  OB_CHECK(wr::science(*g,expected,scratch,e,'h')&&validate_semantics(*g,{.memory=&scratch},e)&&
    validate_semantics_dense(*g,{.memory=&scratch},e));
  char path[640]{};snprintf(path,sizeof path,"%s/evaluation-%u.pb",directory,sequence);
  native_save_metrics encoded{};OB_REQUIRE(w.save_graph(owned,path,writer,e,encoded)&&
    w.load("reloaded",path,restored,e)&&w.drop_graph(owned,e));g=w.graph_view(restored,e);OB_REQUIRE(g);
  OB_CHECK(wr::science(*g,expected,scratch,e,'h')&&encoded.bytes_written==encoded.encoded_bytes&&
    !writer.current()&&!scratch.current()&&w.object_count()==1&&!unlink(path));
  OB_REQUIRE(w.drop_graph(restored,e));
}
void selected(const larch3::resident_merger_auto_best_report& r){
  OB_CHECK(r.evaluation_complete&&r.evaluated[0]==6&&r.negative[0]==6&&r.selected_count[0]==4&&
    r.queries==6&&r.common.baseline_score[0].score==6&&!r.common.baseline_score[0].ua_score&&
    r.common.phase.jobs[0].search.pairs==56&&r.common.phase.jobs[0].search.scored_pairs==56&&
    r.common.phase.jobs[0].search.query_count==57);
  for(unsigned k=0;k<4;++k){const auto& x=r.selected[0][k];OB_CHECK(x.move.candidate_index==indices[k]&&
    x.move.src==sources[k]&&x.move.dst==destinations[k]&&x.move.score==5&&!x.move.ua_score&&
    x.parsimony_delta==-1&&x.cost==-3&&x.novel_partitions==2);}
}
void evaluation_history(const larch3::resident_merger_auto_best_report& r,unsigned lanes,unsigned workers){
  const auto& q=r.evaluation_waves;
  if(lanes==1){OB_CHECK(!q.lanes&&!q.attempted&&!q.submitted&&!q.working.owners&&!q.assigned.owners);return;}
  OB_CHECK(q.lanes==4&&q.lane_reserved_bytes==80*ob::mib&&q.attempted==2&&q.verified==2&&q.completed==2&&
    q.initialized_lanes==6&&q.submitted==6&&q.succeeded==6&&!q.failed&&!q.cancelled&&
    q.generated==6&&q.queries==6&&q.evaluated==6&&q.last_count==2&&q.last_source_id==12&&
    !q.last_stage&&!q.last_generation&&q.last_batch.started&&q.last_batch.submitted==2&&
    q.last_batch.succeeded==2&&q.last_batch.workers_used==(workers==1?1u:2u)&&
    q.working.owners==4&&q.assigned.owners==4&&q.working.limit_bytes==16*ob::mib&&
    q.assigned.limit_bytes==64*ob::mib&&!q.working.current_bytes&&!q.assigned.current_bytes&&
    q.working.allocations&&q.assigned.allocations);
  for(unsigned i=0;i<2;++i){const auto& lane=q.last[i];const auto& a=lane.replay.assignment;
    OB_CHECK(lane.initialized&&lane.replay.eligible&&lane.replay.begun&&lane.replay.rolled_back&&
      lane.replay.selected.candidate_index==indices[4+i]&&lane.replay.selected.src==sources[4+i]&&
      lane.replay.selected.dst==destinations[4+i]&&a.attempted&&a.verified&&!a.add_attempted&&!a.added&&
      a.score==5&&!a.ua_score&&a.nodes==11&&a.edges==10&&lane.term.attempted&&lane.term.complete&&
      lane.term.query.novel_partitions==2&&lane.term.cost==-3&&lane.working.trial_started==1&&
      lane.working.trial_rolled_back==1&&!lane.working.trial_committed);}
  for(unsigned i=2;i<4;++i)OB_CHECK(!q.last[i].initialized&&!q.last[i].replay.assignment.attempted&&!q.last[i].term.attempted);
}
void complete_evaluation(const ob::files& files,unsigned workers,unsigned lanes,unsigned sequence){
  memory_budget main{64*ob::mib};error e{};auto o=ob::options(workers);
  {larch3::workspace w{main,o};const auto idle=main.current();
    for(unsigned reuse=0;reuse<2;++reuse){ob::inputs h{};OB_REQUIRE(ob::open_builder(w,files.stars,h,e));
      const auto* input=w.graph_view(h.base,e);OB_REQUIRE(input);fitch_test::frozen frozen{*input};
      const auto live=main.current(),reserved=w.reserved_bytes();larch3::resident_merger_auto_rounds_report r{};
      const auto p=evaluation(lanes);OB_REQUIRE(w.collect_merger_auto_rounds(h.merger,12,1,p,r,e));
      const auto& best=r.last.last;selected(best);evaluation_history(best,lanes,workers);ob::drained(r);
      const auto calls=lanes==1?6u:2u;
      OB_CHECK(r.completed&&r.completed_iterations==1&&r.baseline_added==1&&r.alternatives_added==4&&
        r.public_add_attempts==5&&r.status.nodes==14&&r.status.edges==29&&
        r.initial.preparation.minimum_mutations==6&&r.initial.preparation.minimum_trees==1&&
        r.initial.rows[0].score==6&&!r.initial.rows[0].ua_score&&
        best.evaluation_batches_attempted==calls&&best.evaluation_batches_verified==calls&&best.evaluation_batches_completed==calls&&
        r.merge.graphs_added==6&&r.merge.source_nodes==64&&r.merge.source_edges==58&&
        r.merge.duplicate_nodes==45&&r.merge.duplicate_edges==29&&
        main.current()==live&&w.reserved_bytes()==reserved&&w.object_count()==1&&ob::immutable(frozen,*input));
      exact_published(w,h,ob::star(2),files.directory,sequence+reuse,e);OB_CHECK(main.current()==idle);
    }
  }OB_CHECK(!main.current());
}
void failed_evaluation(const ob::files& files,unsigned workers,unsigned sequence){
  memory_budget main{64*ob::mib},scratch{16*ob::mib};error e{};
  {larch3::workspace w{main,ob::options(workers)};ob::inputs h{};OB_REQUIRE(ob::open_builder(w,files.stars,h,e));
    // A previously published output survives the rejected new candidate wave.
    larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report publication{};
    OB_REQUIRE(w.publish_merger_prepared("prior",h.merger,prior,publication,e));
    const auto* old=w.graph_view(prior,e);const auto* source=w.graph_view(h.base,e);OB_REQUIRE(old&&source);
    fitch_test::frozen saved_old{*old},saved_source{*source};const auto live=main.current(),reserved=w.reserved_bytes();
    auto p=evaluation(4);p.radii.scoring.evaluation_output_bytes=1;larch3::resident_merger_auto_rounds_report r{};
    const bool completed=w.collect_merger_auto_rounds(h.merger,12,1,p,r,e);
    printf("C331 failed evaluation workers=%u returned=%u code=%u completed=%u baseline=%llu alternatives=%llu public_adds=%llu\n",workers,unsigned(completed),unsigned(e.code),unsigned(r.completed),
      (unsigned long long)r.baseline_added,(unsigned long long)r.alternatives_added,(unsigned long long)r.public_add_attempts);
    // CURRENT rounds publish their baseline after scan/evaluation/import.
    // Direct assigned-TREE collectors instead retain baseline-first ordering.
    OB_CHECK(!completed&&e.code==errc::resource_limit&&!r.completed);
    OB_CHECK(!r.baseline_added&&!r.alternatives_added&&!r.public_add_attempts);
    const auto& best=r.last.last;const auto& q=best.evaluation_waves;
    printf("C331 failed wave lanes=%llu attempted=%llu verified=%llu completed=%llu initialized=%llu submitted=%llu failed=%llu owners=%llu/%llu graphs=%llu nodes=%llu edges=%llu\n",
      (unsigned long long)q.lanes,(unsigned long long)q.attempted,(unsigned long long)q.verified,(unsigned long long)q.completed,
      (unsigned long long)q.initialized_lanes,(unsigned long long)q.submitted,(unsigned long long)q.failed,
      (unsigned long long)q.working.owners,(unsigned long long)q.assigned.owners,(unsigned long long)best.common.merge.graphs_added,
      (unsigned long long)best.common.merge.source_nodes,(unsigned long long)best.common.merge.source_edges);
    OB_CHECK(!best.evaluation_complete&&!best.evaluated[0]&&!best.negative[0]&&!best.selected_count[0]&&!best.queries&&
      q.lanes==4&&q.attempted==1&&!q.verified&&!q.completed&&q.initialized_lanes==4&&
      q.submitted==4&&q.failed==4&&!q.succeeded&&!q.cancelled&&!q.generated&&!q.queries&&!q.evaluated&&
      q.last_count==4&&q.last_batch.started&&q.last_batch.submitted==4&&q.last_batch.failed==4&&
      !q.last_batch.succeeded&&!q.last_batch.cancelled&&q.last_batch.workers_used==workers&&
      q.working.owners==4&&q.assigned.owners==4&&q.assigned.limit_bytes==4&&
      best.common.merge.graphs_added==1&&best.common.merge.source_nodes==10&&best.common.merge.source_edges==9&&
      best.common.status.phase==larch3::merger_phase::ready);
    for(unsigned i=0;i<4;++i){const auto& lane=q.last[i];OB_CHECK(lane.initialized&&lane.replay.eligible&&
      lane.replay.begun&&lane.replay.rolled_back&&lane.replay.selected.candidate_index==indices[i]&&
      lane.replay.assignment.attempted&&!lane.replay.assignment.verified&&!lane.replay.assignment.add_attempted&&
      !lane.replay.assignment.added&&lane.replay.assignment.problem==errc::resource_limit&&
      lane.working.trial_started==1&&lane.working.trial_rolled_back==1&&!lane.working.trial_committed&&!lane.term.attempted);}
    ob::drained(r);OB_CHECK(main.current()==live&&w.reserved_bytes()==reserved&&
      ob::immutable(saved_old,*old)&&ob::immutable(saved_source,*source)&&wr::science(*old,ob::star(),scratch,e,'h'));
    OB_REQUIRE(w.drop_graph(prior,e));exact_published(w,h,ob::star(),files.directory,sequence,e);
  }OB_CHECK(!main.current()&&!scratch.current());
}
// Explicit endpoint union for the 16-key neutral walk. These are semantic role
// numbers and fixed directed edge weights, independent of native node layout.
fc::model fanout_union(){auto m=ob::star();m.nodes=20;
  m.state[12][0]=1;m.state[14][0]=2;m.state[18][0]=3;
  const uint64_t roots[]{11,13,15,17,19};
  const uint64_t children[5][7]{{10,3,4,5,7,8,9},{10,3,12,7,8,9},
    {2,3,4,5,14,8,9},{16,3,4,5,8,9},{10,3,4,5,7,18}};
  const float weights[5][7]{{1,3,4,5,7,8,9},{1,3,1,7,8,9},
    {1,3,4,5,1,8,9},{1,3,4,5,8,9},{1,3,4,5,7,1}};
  const unsigned counts[]{7,6,7,6,6};
  for(unsigned r=0;r<5;++r){fc::add(m,0,roots[r],0,-0.0f);
    for(unsigned c=0;c<counts[r];++c)fc::add(m,roots[r],children[r][c],c,weights[r][c]);}
  fc::add(m,10,2,0,1);fc::add(m,10,6,1,1);fc::add(m,12,4,0,1);fc::add(m,12,5,1,1);
  fc::add(m,14,6,0,1);fc::add(m,14,7,1,1);fc::add(m,16,2,0,1);fc::add(m,16,14,1,1);
  fc::add(m,18,8,0,1);fc::add(m,18,9,1,1);return m;
}
void complete_fanout(const ob::files& files,unsigned workers,unsigned sequence){
  memory_budget main{64*ob::mib};error e{};
  {larch3::workspace w{main,ob::options(workers)};ob::inputs h{};OB_REQUIRE(ob::open_builder(w,files.stars,h,e));
    const auto* input=w.graph_view(h.base,e);OB_REQUIRE(input);fitch_test::frozen frozen{*input};
    const auto live=main.current(),reserved=w.reserved_bytes();larch3::resident_merger_walk_fanout_report r{};
    OB_REQUIRE(w.walk_merger_fanout(h.merger,1979,16,1,{2,128,1,1979,0,0},{2,128,6},
      {4,4*ob::mib,16*ob::mib},r,e));
    const auto& common=r.common;const auto& f=r.fanout;const auto& q=f.materialization_waves;
    OB_CHECK(common.completed&&common.baseline_added==1&&common.endpoint_added==1&&f.completed&&
      f.ranked_moves==6&&f.alternatives_added==6&&f.jobs[0].search.pairs==68&&
      f.jobs[0].search.scored_pairs==66&&f.jobs[0].search.baseline_score==6&&!f.jobs[0].search.baseline_ua_score&&
      common.phase.jobs[0].search.accepted_steps==1&&common.phase.jobs[0].search.neutral_commits==1&&
      common.phase.jobs[0].search.last.chosen_index==28&&common.phase.jobs[0].search.rng_draws==1&&
      common.merge.graphs_added==9&&common.merge.source_nodes==102&&common.merge.source_edges==93&&
      common.merge.duplicate_nodes==74&&common.merge.duplicate_edges==37&&!common.merge.add_failures);
    constexpr uint64_t native_indices[]{16,24,35,45,50,58};
    for(unsigned k=0;k<6;++k){const auto& rank=f.rank[k];const auto& a=rank.jobs[0];
      OB_CHECK(rank.rank==k&&rank.eligible==1&&rank.added==1&&a.selected.candidate_index==native_indices[k]&&
        a.selected.src==sources[k]&&a.selected.dst==destinations[k]&&a.assignment.verified&&a.assignment.added&&
        a.assignment.score==5&&!a.assignment.ua_score);}
    OB_CHECK(q.lanes==4&&q.attempted==2&&q.verified==2&&q.completed==2&&q.initialized_lanes==6&&
      q.submitted==6&&q.succeeded==6&&q.generated==6&&!q.failed&&!q.cancelled&&!q.queries&&!q.evaluated&&
      q.preparation_attempted==2&&q.preparation_completed==2&&q.preparation_submitted==6&&q.preparation_succeeded==6&&
      !q.preparation_failed&&!q.preparation_cancelled&&q.last_count==2&&q.last_source_id==16&&
      q.last_batch.submitted==2&&q.last_batch.succeeded==2&&q.last_batch.workers_used==(workers==1?1u:2u)&&
      q.last_preparation_batch.submitted==2&&q.last_preparation_batch.succeeded==2&&
      q.last_preparation_batch.workers_used==(workers==1?1u:2u)&&
      q.working.owners==4&&q.assigned.owners==4&&!q.working.current_bytes&&!q.assigned.current_bytes);
    for(unsigned i=0;i<2;++i){const auto& lane=q.last[i];OB_CHECK(lane.initialized&&lane.rank==4+i&&
      lane.source_id==16&&lane.native_pairs==68&&lane.selected_count==6&&lane.replay.begun&&lane.replay.rolled_back&&
      lane.replay.assignment.verified&&lane.replay.assignment.added&&lane.preparation.prepared&&
      lane.prepared_add.attempted&&lane.prepared_add.added&&!lane.term.attempted&&
      lane.working.trial_started==1&&lane.working.trial_rolled_back==1&&!lane.working.trial_committed);}
    OB_CHECK(!common.source_budget.current_bytes&&!common.controller.current_bytes&&!common.working[0].current_bytes&&
      !common.assigned[0].current_bytes&&main.current()==live&&w.reserved_bytes()==reserved&&ob::immutable(frozen,*input));
    const auto expected=fanout_union();uint64_t mutations{};
    for(uint64_t a=0;a<expected.edges;++a)for(unsigned s=0;s<3;++s)
      mutations+=expected.state[expected.arcs[a].parent][s]!=expected.state[expected.arcs[a].child][s];
    OB_CHECK(expected.nodes==20&&expected.edges==56&&mutations==30);
    exact_published(w,h,expected,files.directory,sequence,e);
  }OB_CHECK(!main.current());
}
} // namespace
int main(){ob::files files{};if(!files.good)return 1;
  complete_evaluation(files,1,1,0);complete_evaluation(files,1,4,2);complete_evaluation(files,4,4,4);
  failed_evaluation(files,1,6);failed_evaluation(files,4,7);
  complete_fanout(files,1,8);complete_fanout(files,4,9);
  if(!ob::failures)puts("C331 full evaluation and fanout consumers retain exact ranked payloads, phase reuse, joined refusal outputs and source-free ownership");
  return ob::failures?1:0;
}
