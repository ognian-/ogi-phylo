#include "optimizer_all_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace oa=optimizer_all_test;namespace rf=weighted_refresh_test;namespace wr=weighted_radii_test;
namespace wt=radius_walk_test;namespace ac=all_collect_test;namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"ALL materialization wave science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
// Reverse star directions repeat a payload; both physical occurrences import.
// The binary refresh fixture additionally checks distinct edge-weight minima.
fc::model star(unsigned families=0){fc::model m{};m.nodes=10+2*families;fc::add(m,0,1,0,-0.0f);
  for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}
  for(unsigned color=1;color<=families;++color){const auto root=8+2*color,graft=root+1;m.state[graft][0]=uint8_t(color);fc::add(m,0,root,0,-0.0f);
    unsigned clade{};for(unsigned i=0;i<8;++i){if(i==2*color){fc::add(m,root,graft,clade++,1);++i;}else fc::add(m,root,2+i,clade++,float(i+2));}
    fc::add(m,graft,2+2*color,0,1);fc::add(m,graft,3+2*color,1,1);}return m;}
// Three exterior C leaves uniquely fix their shared parent to C at site2:
// C costs UA1+boundary1, whereas A costs three exterior changes.
fc::model proper(unsigned families=0){fc::model m{};m.nodes=14+2*families;m.state[1][1]=1;fc::add(m,0,1,0,11);fc::add(m,1,2,0,17);
  for(unsigned i=0;i<3;++i){m.name[3+i]=uint8_t('i'+i);m.state[3+i][1]=1;fc::add(m,1,3+i,1+i,float(23+2*i));}
  for(unsigned i=0;i<8;++i){m.name[6+i]=uint8_t('a'+i);m.state[6+i][0]=uint8_t(i/2);fc::add(m,2,6+i,i,float(i+2));}
  for(unsigned color=1;color<=families;++color){const auto root=12+2*color,graft=root+1;m.state[graft][0]=uint8_t(color);fc::add(m,1,root,0,17);
    unsigned clade{};for(unsigned i=0;i<8;++i){if(i==2*color){fc::add(m,root,graft,clade++,1);++i;}else fc::add(m,root,6+i,clade++,float(i+2));}
    fc::add(m,graft,6+2*color,0,1);fc::add(m,graft,7+2*color,1,1);}return m;}
wt::model tree(const fc::model& source){wt::model m{};m.root=0;m.slots=m.count=m.source_nodes=source.nodes;m.edge_slots=source.edges;
  for(uint64_t n=0;n<source.nodes;++n){m.active[n]=n;m.nodes[n].active=true;m.nodes[n].kind=!n?node_kind::ua:source.name[n]?node_kind::leaf:node_kind::inner;
    for(unsigned s=0;s<3;++s)m.nodes[n].bases[s]=source.state[n][s];}
  for(uint64_t e=0;e<source.edges;++e){const auto& a=source.arcs[e];m.edges[e]={a.parent,a.child,a.weight,true};m.nodes[a.parent].children[m.nodes[a.parent].degree++]=a.child;
    m.nodes[a.child].parent=a.parent;m.nodes[a.child].incoming=e;}return m;}
constexpr uint64_t indices[]{16,23,32,39,48,55},sources[]{4,5,6,7,8,9},destinations[]{5,4,7,6,9,8};
uint64_t mutations(const fc::model& m){uint64_t count{};for(uint64_t e=0;e<m.edges;++e)for(unsigned s=0;s<3;++s)count+=m.state[m.arcs[e].parent][s]!=m.state[m.arcs[e].child][s];return count;}
void literal_star(const wt::model& m,uint64_t baseline,uint64_t expected_ua){uint64_t score{},ua{};int32_t assigned[wt::capacity][3]{};REQUIRE(m.score(score,ua,assigned));CHECK(score==baseline&&ua==expected_ua);
  wt::pair pairs[wt::pair_capacity]{};size_t count{};REQUIRE(m.enumerate(2,pairs,count));CHECK(count==56);uint64_t profitable{};
  for(uint64_t i=0;i<count;++i){CHECK(pairs[i].valid);if(pairs[i].score>=score)continue;REQUIRE(profitable<6);CHECK(i==indices[profitable]&&pairs[i].src==sources[profitable]&&
    pairs[i].dst==destinations[profitable]&&pairs[i].score==baseline-1&&pairs[i].ua==expected_ua);++profitable;}CHECK(profitable==6);}
void literals(){literal_star(tree(star()),6,0);CHECK(star(3).nodes==16&&star(3).edges==39&&mutations(star(3))==21);
  const auto full_source=proper();const auto full=tree(full_source);uint64_t score{},ua{};int32_t assigned[wt::capacity][3]{};REQUIRE(full.score(score,ua,assigned));CHECK(score==8&&ua==1&&mutations(full_source)==8&&assigned[1][1]==1&&assigned[2][1]==0);
  for(uint64_t n=0;n<full_source.nodes;++n)for(unsigned s=0;s<3;++s)CHECK(assigned[n][s]==full_source.state[n][s]);
  const auto fragment=fc::fragment(proper(),2);literal_star(tree(fragment),7,1);CHECK(fragment.state[0][1]==1&&proper(3).nodes==20&&proper(3).edges==43&&mutations(proper(3))==26);
  oa::trajectory expected{};REQUIRE(oa::ladder(true,3,expected));CHECK(expected.baselines==3&&expected.alternatives==4&&expected.refreshes==2&&oa::same(expected.output,oa::refresh_expected())&&
    expected.output.nodes==19&&expected.output.count==31&&expected.output.mutations==20&&expected.stages[0].profitable==2&&expected.stages[1].profitable==2&&!expected.stages[2].profitable);}
struct inventory{larch3::object_handle h[16]{};};
larch3::workspace_options options(unsigned workers){auto o=larch3_test::options(workers==1?storage_backend::chain:storage_backend::cdra,workers);o.aggregate_bytes=2048*mib;return o;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,inventory& held,error& e){larch3::object_handle input{};larch3::resident_merger_begin_report begin{};
  if(!w.load("input",path,input,e)||!w.begin_merger("builder",input,h,begin,e)||!w.drop_graph(input,e))return false;
  for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);if(!w.load(name,path,held.h[i],e))return false;}return w.object_count()==16;}
bool unchanged(const fitch_test::frozen& frozen,const graph& g){bool same=frozen.count==fitch_test::frozen::size(g);if(same)frozen.transfer(g,nullptr,same);
  return same&&frozen.live==g.memory->current()&&!memcmp(&frozen.metrics,&g.metrics,sizeof frozen.metrics)&&!memcmp(&frozen.genomes,&g.genome_storage.metrics(),sizeof frozen.genomes);}
larch3::automatic_round_options policy(unsigned lanes,unsigned stages=1,bool refresh=false){larch3::automatic_round_options p{};p.move_policy=larch3::automatic_move_policy::all_profitable;
  p.sample_seed=1979;p.max_iterations=1;p.patience=4;p.source_bytes=p.initial_tree_bytes=32*mib;p.sampling_policy=minimum_sampling_policy::full_minimum_trees;
  p.selection.switch_after=__UINT64_MAX__;p.selection.selection_seed=1979;p.selection.radius=2;p.selection.pair_cap=64;
  p.radii.max_stages=stages;p.radii.refresh_whole=refresh;p.radii.refresh_seed=1979;p.radii.refresh_source_bytes=32*mib;
  auto& s=p.radii.scoring;s.delta_ceiling=-1;s.max_moves=0;s.query_bytes=0;s.scan_lanes=1;s.evaluation_lanes=lanes;s.evaluation_work_bytes=4*mib;s.evaluation_output_bytes=16*mib;return p;}
void history(const merge_metrics& m,uint64_t graphs,uint64_t nodes,uint64_t edges,uint64_t duplicate_nodes,uint64_t duplicate_edges){CHECK(m.graphs_added==graphs&&m.add_calls==graphs&&m.add_successes==graphs&&!m.add_failures&&
  m.source_nodes==nodes&&m.source_edges==edges&&m.duplicate_nodes==duplicate_nodes&&m.duplicate_edges==duplicate_edges);}
void weighted_zero(const larch3::resident_merger_auto_best_report& r){CHECK(!r.evaluation_complete&&!r.captured&&!r.partition_prefix&&!r.queries&&!r.evaluation_batches_attempted&&
  !r.evaluation_batches_verified&&!r.evaluation_batches_completed&&!r.evaluation_last.eligible&&!r.evaluation_last.batch.started);
  for(unsigned i=0;i<4;++i){CHECK(!r.evaluated[i]&&!r.negative[i]&&!r.selected_count[i]&&!r.cost_last[i].attempted&&!r.query[i].limit_bytes&&!r.query[i].allocations&&!r.query[i].current_bytes);
    for(const auto& s:r.selected[i])CHECK(s.move.candidate_index==spr_no_id&&s.move.src==spr_no_id&&s.move.dst==spr_no_id&&s.move.lca==spr_no_id&&!s.move.score&&!s.move.ua_score&&!s.cost&&!s.novel_partitions);}}
void closed(const larch3::resident_merger_auto_rounds_report& r){const auto& d=r.last.last;const auto& c=d.common;weighted_zero(d);CHECK(!r.initial_source.current_bytes&&!r.initial_trees[0].current_bytes&&
  !r.last.refresh_source.current_bytes&&!c.controller.current_bytes&&!c.working[0].current_bytes&&!c.assigned[0].current_bytes&&!c.extracted[0].current_bytes&&
  !d.parallel.working.current_bytes&&!d.parallel.scoring.current_bytes&&!d.verification.scoring.current_bytes&&!d.generation.scoring.current_bytes&&
  !d.evaluation_waves.working.current_bytes&&!d.evaluation_waves.assigned.current_bytes);}
void source_free(larch3::workspace& w,larch3::merger_handle h,const inventory& held,const char* directory,const fc::model* model,const ac::projection* projection,error& e){
  for(auto g:held.h)REQUIRE(w.drop_graph(g,e));larch3::object_handle owned{},restored{};larch3::resident_merger_prepared_publish_report published{};larch3::resident_merger_retire_report retired{};
  REQUIRE(w.publish_merger_prepared("owned",h,owned,published,e)&&w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes);const auto* g=w.graph_view(owned,e);REQUIRE(g);
  memory_budget scratch{16*mib},writer{8*mib};const auto exact=[&](const graph& value){return model?wr::science(value,*model,scratch,e,'k'):projection&&ac::science(value,*projection)&&
    validate_semantics(value,{.memory=&scratch},e)&&validate_semantics_dense(value,{.memory=&scratch},e);};CHECK(exact(*g));
  static unsigned sequence{};char saved[600]{};snprintf(saved,sizeof saved,"%s/owned%u.pb",directory,sequence++);native_save_metrics encoded{};
  REQUIRE(w.save_graph(owned,saved,writer,e,encoded)&&w.load("restored",saved,restored,e)&&w.drop_graph(owned,e));g=w.graph_view(restored,e);REQUIRE(g);CHECK(exact(*g)&&
    !scratch.current()&&!writer.current()&&encoded.encoded_bytes==encoded.bytes_written&&w.object_count()==1&&!unlink(saved));}
void waves(const larch3::resident_merger_auto_best_report& r,unsigned lanes,uint64_t count,uint64_t calls,uint64_t last_count,uint64_t id,uint64_t stage,uint64_t generation){
  weighted_zero(r);const auto& w=r.evaluation_waves;if(lanes==1){CHECK(!w.lanes&&!w.attempted&&!w.verified&&!w.completed&&!w.generated&&!w.last_count&&!w.last_batch.started&&
    !w.working.owners&&!w.assigned.owners&&!w.working.allocations&&!w.assigned.allocations);return;}
  CHECK(w.lanes==lanes&&w.lane_reserved_bytes==lanes*20*mib&&w.attempted==calls&&w.verified==calls&&w.completed==calls&&w.initialized_lanes==count&&w.submitted==count&&
    w.succeeded==count&&!w.failed&&!w.cancelled&&w.generated==count&&!w.queries&&!w.evaluated&&w.last_count==last_count);
  if(!count){CHECK(!w.working.owners&&!w.assigned.owners&&!w.last_batch.started);return;}
  CHECK(w.last_source_id==id&&w.last_stage==stage&&w.last_generation==generation&&w.last_batch.started&&w.last_batch.submitted==last_count&&w.last_batch.succeeded==last_count&&
    !w.last_batch.failed&&!w.last_batch.cancelled&&w.working.owners==lanes&&w.assigned.owners==lanes&&w.working.limit_bytes==lanes*4*mib&&w.assigned.limit_bytes==lanes*16*mib&&
    !w.working.current_bytes&&!w.assigned.current_bytes&&w.working.allocations&&w.assigned.allocations&&w.working.peak_upper_bound_bytes&&w.assigned.peak_upper_bound_bytes);
  for(uint64_t i=0;i<last_count;++i){const auto& p=w.last[i];CHECK(p.initialized&&p.replay.eligible&&p.replay.begun&&p.replay.rolled_back&&p.replay.assignment.attempted&&
    p.replay.assignment.verified&&p.replay.assignment.add_attempted&&p.replay.assignment.added&&!p.term.attempted&&p.working.trial_started==1&&p.working.trial_rolled_back==1&&!p.working.trial_committed);}
  for(uint64_t i=last_count;i<4;++i)CHECK(!w.last[i].initialized&&!w.last[i].replay.eligible&&!w.last[i].replay.assignment.attempted);}
void stars(const char* path,const char* directory,unsigned lanes,unsigned workers){memory_budget main{64*mib};error e{};
  {const auto o=options(workers);larch3::workspace w{main,o};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.h[0],e);REQUIRE(source);
    fitch_test::frozen frozen{*source};const auto current=main.current(),reserved=w.reserved_bytes();const auto p=policy(lanes);larch3::resident_merger_auto_rounds_report n{};
    REQUIRE(w.collect_merger_auto_rounds(h,12,1,p,n,e));const auto& d=n.last.last;const auto& c=d.common;const uint64_t calls=lanes==1?6u:2u;
    CHECK(n.completed&&n.completed_iterations==1&&n.observed_pre_iteration_objective==6&&n.baseline_added==1&&n.alternatives_added==6&&n.public_add_attempts==7&&n.status.nodes==16&&n.status.edges==39&&
      n.initial.preparation.minimum_trees==1&&n.initial.rows[0].score==6&&!n.initial.rows[0].ua_score&&c.phase.jobs[0].search.pairs==56&&c.phase.jobs[0].search.scored_pairs==56&&
      c.phase.jobs[0].search.profitable_pairs==6&&c.phase.jobs[0].search.ranked_moves==6&&c.baseline_added==1&&c.alternatives_added==6&&
      c.replay_batches_attempted==calls&&c.replay_batches_verified==calls&&c.replay_batches_completed==calls&&n.last.stages[0].import_batches==calls&&!n.last.stages[0].evaluation_batches&&
      c.last.rank==5&&c.last.jobs[0].selected.candidate_index==55&&c.last.jobs[0].selected.src==9&&c.last.jobs[0].selected.dst==8&&c.last.jobs[0].assignment.added&&
      n.reserved_bytes==reserved+o.controller_bytes+p.source_bytes+p.initial_tree_bytes+o.working_bytes+2*o.output_bytes+(lanes>1?lanes*20*mib:0));
    waves(d,lanes,6,2,2,12,0,0);if(lanes>1){CHECK(!c.last.batch.started);for(unsigned i=0;i<2;++i){const auto& last=d.evaluation_waves.last[i];CHECK(last.replay.selected.candidate_index==indices[4+i]&&
      last.replay.selected.src==sources[4+i]&&last.replay.selected.dst==destinations[4+i]&&last.replay.assignment.score==5&&!last.replay.assignment.ua_score&&
      last.replay.assignment.nodes==11&&last.replay.assignment.edges==10&&last.working.node_slots==11&&last.working.edge_slots==12);}}
    const uint64_t trials=lanes==1?62u:56u;CHECK(c.phase.jobs[0].working.trial_started==trials&&c.phase.jobs[0].working.trial_rolled_back==trials&&!c.phase.jobs[0].working.trial_committed&&
      c.phase.jobs[0].working.node_slots==10+trials&&c.phase.jobs[0].working.edge_slots==9+3*trials&&main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));
    history(n.merge,8,86,78,63,39);closed(n);const auto expected=star(3);source_free(w,h,held,directory,&expected,nullptr,e);
  }CHECK(!main.current());}
void anchored(const char* path,const char* directory){memory_budget main{64*mib};error e{};auto o=options(4);o.max_search_leaves=16;
  {larch3::workspace w{main,o};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.h[0],e);REQUIRE(source);
    fitch_test::frozen frozen{*source};const auto current=main.current(),reserved=w.reserved_bytes();auto p=policy(2,2,true);p.selection.iteration=p.selection.switch_after=1;
    p.selection.min_leaves=p.selection.max_leaves=8;larch3::resident_merger_auto_rounds_report n{};REQUIRE(w.collect_merger_auto_rounds(h,12,1,p,n,e));const auto& d=n.last.last;const auto& c=d.common;const auto& row=c.rows[0];
    CHECK(n.completed&&n.completed_iterations==1&&n.observed_pre_iteration_objective==8&&n.initial.rows[0].score==8&&n.initial.rows[0].ua_score==1&&
      row.proper&&!row.whole&&row.extracted&&row.validated&&row.boundary_entries==1&&row.selection.selected_node==2&&row.selection.selected_leaves==8&&!row.selection.rng_draws&&
      c.baseline_score[0].score==7&&c.baseline_score[0].ua_score==1&&c.phase.jobs[0].search.baseline_score==7&&c.phase.jobs[0].search.baseline_ua_score==1&&
      c.phase.jobs[0].search.profitable_pairs==6&&c.phase.jobs[0].search.ranked_moves==6&&c.fragment_baselines_added==1&&c.fragment_alternatives_added==6&&
      !c.whole_baselines_added&&!c.whole_alternatives_added&&c.replay_batches_attempted==3&&c.replay_batches_verified==3&&c.replay_batches_completed==3&&c.last.rank==5&&
      c.last.jobs[0].assignment.score==6&&c.last.jobs[0].assignment.ua_score==1&&n.baseline_added==1&&n.alternatives_added==6&&n.public_add_attempts==7&&
      n.completed_stages==1&&!n.refresh_completed&&!n.last.refresh_attempts&&n.last.radius_bound_reached&&!n.last.stage_limit_reached&&n.last.depth[0]==1&&n.last.radius_bound[0]==2&&
      !n.last.private_whole_source[0]&&!n.last.source_generation[0]&&n.last.working_initializations[0]==1&&!n.last.temporary_initializations[0]&&
      n.merge.graphs_added==1&&n.merge.source_nodes==14&&n.merge.source_edges==13&&n.merge.fragment_calls==7&&n.merge.fragment_context_attachments==7&&n.status.nodes==20&&n.status.edges==43);
    waves(d,2,6,3,2,12,0,0);for(unsigned i=0;i<2;++i){const auto& lane=d.evaluation_waves.last[i];CHECK(lane.replay.selected.candidate_index==indices[4+i]&&lane.replay.selected.src==sources[4+i]&&
      lane.replay.selected.dst==destinations[4+i]&&lane.replay.assignment.score==6&&lane.replay.assignment.ua_score==1&&lane.replay.assignment.nodes==11&&lane.replay.assignment.edges==10);}
    CHECK(c.phase.jobs[0].working.trial_started==56&&c.phase.jobs[0].working.trial_rolled_back==56&&!c.phase.jobs[0].working.trial_committed&&
      c.extracted[0].allocations&&main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));
    closed(n);const auto expected=proper(3);source_free(w,h,held,directory,&expected,nullptr,e);
  }CHECK(!main.current());}
void inspect(larch3::workspace& w,larch3::merger_handle h,memory_budget& main,uint64_t next,error& e){const auto current=main.current(),allocations=main.allocation_count(),copies=main.tracked_copy_bytes(),reserved=w.reserved_bytes();
  larch3::resident_merger_optimize_status_report s{};REQUIRE(w.inspect_merger_automatic(h,s,e));const auto& p=s.state.operation;const auto& policy=p.rounds.radii.scoring;const auto& a=s.state.progress;
  CHECK(s.initialized&&!s.stale&&s.ready&&s.usable&&s.state.start==12&&s.state.count==1&&p.total_iterations==2&&p.rounds.move_policy==larch3::automatic_move_policy::all_profitable&&
    p.rounds.radii.max_stages==3&&p.rounds.radii.refresh_whole&&policy.parsimony_coefficient==1&&!policy.novelty_coefficient&&policy.delta_ceiling==-1&&!policy.max_moves&&
    policy.evaluation_lanes==4&&policy.evaluation_work_bytes==4*mib&&policy.evaluation_output_bytes==16*mib&&!policy.query_bytes&&policy.scan_lanes==4&&
    a.next_iteration==next&&a.terminal==(next==2)&&!a.failed&&a.objective_observed&&a.best_observed_objective==(next==1?5u:2u)&&!a.idle_iterations&&!a.pending_resume&&
    a.attempted_iterations==next&&a.completed_iterations==next&&a.public_add_attempts==(next==1?7u:10u)&&!a.patience_triggered&&a.iteration_limit_reached==(next==2)&&
    s.current_revision==a.mutation_revision&&main.current()==current&&main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies&&w.reserved_bytes()==reserved);}
void refresh_and_resume(const char* path,const char* directory){oa::trajectory expected{};REQUIRE(oa::ladder(true,3,expected));memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options(4)};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.h[0],e);REQUIRE(source);
    fitch_test::frozen frozen{*source};const auto current=main.current(),reserved=w.reserved_bytes();larch3::automatic_run_options p{};p.total_iterations=2;p.rounds=policy(4,3,true);
    p.rounds.radii.scoring.scan_lanes=4;larch3::resident_merger_auto_chunk_report r{};
    for(uint64_t iteration=0;iteration<2;++iteration){if(!iteration)REQUIRE(w.begin_merger_automatic(h,12,p,r,e));else REQUIRE(w.step_merger_automatic(h,1,r,e));
      const auto& n=r.work.rounds;const auto& ladder=n.last;const auto& d=ladder.last;const auto& c=d.common;const auto start=12+3*iteration;
      CHECK(r.admitted&&r.completed&&r.first_iteration==iteration&&r.run_completed==bool(iteration)&&r.chunk_limit_reached==!iteration&&n.completed_iterations==1&&
        n.iterations[0].iteration==iteration&&n.iterations[0].start==start&&n.iterations[0].observed_pre_iteration_objective==(iteration?2u:5u)&&
        n.iterations[0].initial_sampled_mutations[0]==(iteration?2u:5u)&&n.iterations[0].initial_score[0]==(iteration?2u:4u)&&!n.iterations[0].initial_ua_score[0]&&
        n.baseline_added==3&&n.alternatives_added==(iteration?0u:4u)&&n.public_add_attempts==(iteration?3u:7u)&&n.refresh_completed==(iteration?0u:2u)&&
        ladder.completed_stages==3&&ladder.radius_bound_reached&&!ladder.stage_limit_reached&&n.status.nodes==19&&n.status.edges==31&&
        !c.replay_batches_attempted&&!c.replay_batches_verified&&!c.replay_batches_completed&&!c.last.eligible&&!c.last.batch.started&&c.phase.jobs[0].id==start&&
        !c.phase.jobs[0].search.profitable_pairs&&!c.phase.jobs[0].search.ranked_moves&&!c.phase.jobs[0].working.trial_started);
      for(unsigned s=0;s<3;++s){const auto& stage=ladder.stages[s];const uint64_t profitable=iteration?0:expected.stages[s].profitable;
        CHECK(stage.completed&&stage.source_generation[0]==(iteration?0u:s)&&stage.baseline_added==1&&stage.alternatives_added==profitable&&
          stage.import_batches==(profitable?1u:0u)&&!stage.evaluation_batches&&!stage.evaluated&&!stage.negative&&!stage.selected&&!stage.novelty_queries&&!stage.partition_prefix);}
      if(!iteration){waves(d,4,4,2,2,12,1,1);const auto& refresh=ladder.last_refresh;CHECK(refresh.attempted&&refresh.complete&&refresh.generation==2&&refresh.preparation.minimum_mutations==2&&
          refresh.preparation.minimum_trees==1&&refresh.rows[0].id==14&&refresh.rows[0].score==2&&!refresh.rows[0].ua_score&&ladder.source_generation[0]==2&&
          ladder.working_initializations[0]==3&&ladder.temporary_initializations[0]==2);
        for(unsigned i=0;i<2;++i){const auto& actual=d.evaluation_waves.last[i].replay;const auto& wanted=expected.stages[1].moves[i];CHECK(actual.selected.candidate_index==wanted.index&&
          actual.selected.src==wanted.src&&actual.selected.dst==wanted.dst&&actual.selected.score==wanted.score&&actual.assignment.added);}
        history(n.merge,8,81,75,55,44);
      }else{waves(d,4,0,0,0,15,0,0);CHECK(!ladder.last_refresh.attempted&&!ladder.refresh_source.allocations&&!ladder.source_generation[0]&&
          ladder.working_initializations[0]==1&&!ladder.temporary_initializations[0]);history(n.merge,11,111,102,82,71);}
      closed(n);inspect(w,h,main,iteration+1,e);CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));}
    const auto final=oa::refresh_expected();source_free(w,h,held,directory,nullptr,&final,e);
  }CHECK(!main.current());}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-all-materialization-XXXXXX";if(!mkdtemp(directory))return 1;char paths[3][512]{};
  for(unsigned i=0;i<3;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    const bool emitted=i==2?ac::ct::emit(g,{.memory=&memory},e):fc::emit(i?proper():star(),g,{.memory=&memory},e);if(!emitted||!save_native(g,paths[i],writer,e))return 1;}
  stars(paths[0],directory,1,1);stars(paths[0],directory,4,4);anchored(paths[1],directory);refresh_and_resume(paths[2],directory);
  for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("strict ALL materialization waves preserve six directed imports, proper-UA genomes, refresh weights and saved owner-free outputs");return failures?1:0;}
