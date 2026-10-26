#include "weighted_refresh_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace rf=weighted_refresh_test;namespace wr=weighted_radii_test;namespace wb=weighted_best_test;
namespace wt=radius_walk_test;namespace ac=all_collect_test;namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"evaluation waves science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
// Literal full-tree union: each color's reverse directed move lowers the other
// graft-child edge to1, while preserving the duplicate physical occurrence.
fc::model star(unsigned families=0){fc::model m{};m.nodes=10+2*families;fc::add(m,0,1,0,-0.0f);
  for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}
  for(unsigned color=1;color<=families;++color){const auto root=8+2*color,graft=root+1;m.state[graft][0]=uint8_t(color);fc::add(m,0,root,0,-0.0f);
    unsigned clade{};for(unsigned i=0;i<8;++i){if(i==2*color){fc::add(m,root,graft,clade++,1);++i;}else fc::add(m,root,2+i,clade++,float(i+2));}
    fc::add(m,graft,2+2*color,0,1);fc::add(m,graft,3+2*color,1,1);}return m;}
wt::model star_tree(){const auto source=star();wt::model m{};m.root=0;m.slots=m.count=m.source_nodes=10;m.edge_slots=9;
  for(uint64_t n=0;n<10;++n){m.active[n]=n;m.nodes[n].active=true;m.nodes[n].kind=n==0?node_kind::ua:n==1?node_kind::inner:node_kind::leaf;
    for(unsigned s=0;s<3;++s)m.nodes[n].bases[s]=source.state[n][s];}
  for(uint64_t e=0;e<source.edges;++e){const auto& a=source.arcs[e];m.edges[e]={a.parent,a.child,a.weight,true};m.nodes[a.parent].children[m.nodes[a.parent].degree++]=a.child;
    m.nodes[a.child].parent=a.parent;m.nodes[a.child].incoming=e;}return m;}
uint64_t partitions(const wt::model& m,wb::partition* out){uint64_t masks[wt::capacity]{},order[wt::capacity]{m.root},size=1,count{};
  for(uint64_t i=0;i<size;++i)for(uint64_t c=0;c<m.nodes[order[i]].degree;++c)order[size++]=m.nodes[order[i]].children[c];
  for(uint64_t i=size;i--;){const auto n=order[i];const auto& node=m.nodes[n];if(node.kind==node_kind::leaf)masks[n]=uint64_t{1}<<(n-2);
    else for(uint64_t c=0;c<node.degree;++c)masks[n]|=masks[node.children[c]];
    if(n==m.root||node.kind!=node_kind::inner)continue;auto& p=out[count++];p.degree=node.degree;
    for(uint64_t c=0;c<node.degree;++c)p.parts[c]=masks[node.children[c]];
    for(uint64_t a=1;a<p.degree;++a)for(uint64_t b=a;b&&p.parts[b]<p.parts[b-1];--b){const auto v=p.parts[b];p.parts[b]=p.parts[b-1];p.parts[b-1]=v;}}
  return count;}
uint64_t novelty(const wt::model& before,const wt::model& after){wb::partition a[16]{},b[16]{};const auto na=partitions(before,a),nb=partitions(after,b);uint64_t novel{};
  for(uint64_t i=0;i<nb;++i){bool found{};for(uint64_t j=0;j<na;++j)found|=wb::equal(b[i],a[j]);novel+=!found;}return novel;}
constexpr uint64_t indices[]{16,23,32,39,48,55},sources[]{4,5,6,7,8,9},destinations[]{5,4,7,6,9,8};
void literals(){const auto m=star_tree();uint64_t score{},ua{};int32_t assigned[wt::capacity][3]{};REQUIRE(m.score(score,ua,assigned));CHECK(score==6&&!ua);
  wt::pair pairs[wt::pair_capacity]{};size_t count{};REQUIRE(m.enumerate(2,pairs,count));CHECK(count==56);uint64_t candidates{};
  for(uint64_t i=0;i<count;++i){CHECK(pairs[i].valid);if(pairs[i].score>=score)continue;REQUIRE(candidates<6);auto changed=m;changed.apply(pairs[i].src,pairs[i].dst);
    const auto novel=novelty(m,changed);CHECK(i==indices[candidates]&&pairs[i].src==sources[candidates]&&pairs[i].dst==destinations[candidates]&&pairs[i].score==5&&!pairs[i].ua&&novel==2&&
      int64_t(pairs[i].score)-int64_t(score)-int64_t(novel)==-3);++candidates;}
  const auto out=star(2);uint64_t mutations{};for(uint64_t e=0;e<out.edges;++e)for(unsigned s=0;s<3;++s)mutations+=out.state[out.arcs[e].parent][s]!=out.state[out.arcs[e].child][s];
  CHECK(candidates==6&&out.nodes==14&&out.edges==29&&mutations==16);
  wb::prediction proper{};REQUIRE(wb::predict(wb::proper(),3,1,-1,0,false,false,proper));CHECK(proper.pairs==8&&proper.valid==4&&proper.evaluated==4&&proper.negative==4&&
    proper.best[0].index==2&&proper.best[0].move.src==3&&proper.best[0].move.dst==5&&proper.best[0].novelty==2&&proper.best[0].cost==-2);
  const auto fixed=rf::initial();wr::membership prefix{};REQUIRE(prefix.add(fixed.tree));const larch3::weighted_collect_options rejected{.parsimony_coefficient=0,.novelty_coefficient=1,.delta_ceiling=-1};
  for(unsigned s=0;s<2;++s){wb::prediction p{};REQUIRE(wr::predict(fixed.tree,uint64_t{2}<<s,prefix,rejected,p));CHECK(p.pairs==(s?32u:20u)&&p.valid==(s?24u:12u)&&p.evaluated==(s?6u:2u)&&!p.negative);}
  const auto current=ac::prefix(0);uint64_t scores[16]{},worlds{},best=__UINT64_MAX__,optima{};REQUIRE(ac::world_scores(current,0,scores,worlds));
  for(uint64_t i=0;i<worlds;++i)if(scores[i]<best){best=scores[i];optima=1;}else if(scores[i]==best)++optima;
  CHECK(current.nodes==14&&current.count==19&&current.mutations==15&&worlds==3&&best==4&&optima==1);}
struct inventory{larch3::object_handle h[16]{};size_t count{};};
bool load(larch3::workspace& w,const char* name,const char* path,inventory& held,larch3::object_handle& h,error& e){if(!w.load(name,path,h,e))return false;held.h[held.count++]=h;return true;}
bool fill(larch3::workspace& w,const char* path,inventory& held,error& e){while(held.count<16){char name[24]{};snprintf(name,sizeof name,"held%u",unsigned(held.count));
  larch3::object_handle h{};if(!load(w,name,path,held,h,e))return false;}return w.object_count()==16;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,inventory& held,error& e){larch3::object_handle input{};larch3::resident_merger_begin_report begin{};
  return w.load("input",path,input,e)&&w.begin_merger("builder",input,h,begin,e)&&w.drop_graph(input,e)&&fill(w,path,held,e);}
larch3::workspace_options options(unsigned workers){auto o=larch3_test::options(workers==1?storage_backend::chain:storage_backend::cdra,workers);o.aggregate_bytes=2048*mib;return o;}
bool unchanged(const fitch_test::frozen& frozen,const graph& g){bool equal=frozen.count==fitch_test::frozen::size(g);if(equal)frozen.transfer(g,nullptr,equal);
  return equal&&frozen.live==g.memory->current()&&!memcmp(&frozen.metrics,&g.metrics,sizeof frozen.metrics)&&!memcmp(&frozen.genomes,&g.genome_storage.metrics(),sizeof frozen.genomes);}
void history(const merge_metrics& m,uint64_t graphs,uint64_t nodes,uint64_t edges,uint64_t duplicates,uint64_t duplicate_edges){CHECK(m.graphs_added==graphs&&m.add_calls==graphs&&
  m.add_successes==graphs&&!m.add_failures&&m.source_nodes==nodes&&m.source_edges==edges&&m.duplicate_nodes==duplicates&&m.duplicate_edges==duplicate_edges);}
void source_free(larch3::workspace& w,larch3::merger_handle h,const inventory& held,const char* directory,const fc::model* model,const ac::projection* projection,
                 uint64_t graphs,uint64_t nodes,uint64_t edges,uint64_t duplicates,uint64_t duplicate_edges,error& e){
  for(size_t i=0;i<held.count;++i)REQUIRE(w.drop_graph(held.h[i],e));larch3::object_handle owned{},restored{};larch3::resident_merger_prepared_publish_report published{};larch3::resident_merger_retire_report retired{};
  REQUIRE(w.publish_merger_prepared("owned",h,owned,published,e)&&w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes);history(published.common.merge,graphs,nodes,edges,duplicates,duplicate_edges);
  memory_budget scratch{16*mib},writer{8*mib};const auto* g=w.graph_view(owned,e);REQUIRE(g);CHECK(model?wr::science(*g,*model,scratch,e,'h'):projection&&ac::science(*g,*projection)&&
    validate_semantics(*g,{.memory=&scratch},e)&&validate_semantics_dense(*g,{.memory=&scratch},e));
  static unsigned sequence{};char saved[600]{};snprintf(saved,sizeof saved,"%s/owned%u.pb",directory,sequence++);native_save_metrics encoded{};
  REQUIRE(w.save_graph(owned,saved,writer,e,encoded)&&w.load("restored",saved,restored,e)&&w.drop_graph(owned,e));g=w.graph_view(restored,e);REQUIRE(g);
  CHECK(model?wr::science(*g,*model,scratch,e,'h'):projection&&ac::science(*g,*projection)&&validate_semantics(*g,{.memory=&scratch},e)&&validate_semantics_dense(*g,{.memory=&scratch},e));
  CHECK(!scratch.current()&&!writer.current()&&encoded.encoded_bytes==encoded.bytes_written&&w.object_count()==1&&!unlink(saved));}
larch3::weighted_collect_options scoring(unsigned lanes,int32_t pc=1,int32_t nc=-1,uint64_t k=4){larch3::weighted_collect_options p{};
  p.parsimony_coefficient=pc;p.novelty_coefficient=nc;p.delta_ceiling=-1;p.max_moves=k;p.query_bytes=16*mib;p.scan_lanes=1;
  p.evaluation_lanes=lanes;p.evaluation_work_bytes=4*mib;p.evaluation_output_bytes=16*mib;return p;}
larch3::automatic_round_options normal(unsigned lanes){larch3::automatic_round_options p{};p.sample_seed=1979;p.max_iterations=1;p.patience=4;
  p.source_bytes=p.initial_tree_bytes=32*mib;p.sampling_policy=minimum_sampling_policy::full_minimum_trees;p.selection.switch_after=__UINT64_MAX__;
  p.selection.selection_seed=1979;p.selection.radius=2;p.selection.pair_cap=64;p.radii.max_stages=1;p.radii.scoring=scoring(lanes);return p;}
void closed(const larch3::resident_merger_auto_best_report& r){const auto& c=r.common;CHECK(!c.controller.current_bytes&&!c.working[0].current_bytes&&!c.assigned[0].current_bytes&&
  !c.extracted[0].current_bytes&&!r.query[0].current_bytes&&!r.parallel.working.current_bytes&&!r.parallel.scoring.current_bytes&&!r.verification.scoring.current_bytes&&!r.generation.scoring.current_bytes&&
  !r.evaluation_waves.working.current_bytes&&!r.evaluation_waves.assigned.current_bytes&&r.query[0].limit_bytes==16*mib&&r.query[0].allocations);}
void wave(const larch3::resident_merger_auto_best_report& r,unsigned lanes,uint64_t jobs,uint64_t calls,uint64_t last_count,uint64_t source_id,uint64_t stage,uint64_t generation){
  const auto& p=r.evaluation_waves;if(lanes==1){CHECK(!p.lanes&&!p.lane_reserved_bytes&&!p.attempted&&!p.verified&&!p.completed&&!p.initialized_lanes&&!p.submitted&&!p.succeeded&&
      !p.failed&&!p.cancelled&&!p.generated&&!p.queries&&!p.evaluated&&!p.last_count&&!p.last_batch.started&&!p.working.owners&&!p.assigned.owners&&!p.working.allocations&&!p.assigned.allocations);return;}
  CHECK(p.lanes==lanes&&p.lane_reserved_bytes==lanes*(4*mib+16*mib)&&p.attempted==calls&&p.verified==calls&&p.completed==calls&&p.initialized_lanes==jobs&&
    p.submitted==jobs&&p.succeeded==jobs&&!p.failed&&!p.cancelled&&p.generated==jobs&&p.queries==jobs&&p.evaluated==jobs&&p.last_source_id==source_id&&
    p.last_stage==stage&&p.last_generation==generation&&p.last_count==last_count&&p.last_batch.started&&p.last_batch.submitted==last_count&&p.last_batch.succeeded==last_count&&
    !p.last_batch.failed&&!p.last_batch.cancelled&&p.working.owners==lanes&&p.assigned.owners==lanes&&p.working.limit_bytes==lanes*4*mib&&p.assigned.limit_bytes==lanes*16*mib&&
    !p.working.current_bytes&&!p.assigned.current_bytes&&p.working.allocations&&p.assigned.allocations&&p.working.peak_upper_bound_bytes&&p.assigned.peak_upper_bound_bytes&&
    p.working.peak_upper_bound_bytes<=p.working.limit_bytes&&p.assigned.peak_upper_bound_bytes<=p.assigned.limit_bytes&&!r.evaluation_last.batch.started);
  for(uint64_t i=0;i<last_count;++i){const auto& item=p.last[i];CHECK(item.initialized&&item.replay.eligible&&item.replay.begun&&item.replay.rolled_back&&item.replay.assignment.attempted&&
      item.replay.assignment.verified&&!item.replay.assignment.add_attempted&&!item.replay.assignment.added&&item.term.attempted&&item.term.complete&&
      item.working.trial_started==1&&item.working.trial_rolled_back==1&&!item.working.trial_committed);}
  for(uint64_t i=last_count;i<4;++i)CHECK(!p.last[i].initialized&&!p.last[i].replay.eligible&&!p.last[i].replay.assignment.attempted&&!p.last[i].term.attempted);
}
void stars(const char* path,const char* directory,unsigned lanes,unsigned workers){memory_budget main{64*mib};error e{};
  {const auto o=options(workers);larch3::workspace w{main,o};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.h[0],e);REQUIRE(source);
    fitch_test::frozen frozen{*source};const auto current=main.current(),reserved=w.reserved_bytes();const auto p=normal(lanes);larch3::resident_merger_auto_rounds_report n{};
    REQUIRE(w.collect_merger_auto_rounds(h,12,1,p,n,e));const auto& r=n.last.last;const auto& c=r.common;const uint64_t calls=lanes==1?6u:2u,imports=lanes==1?4u:1u;
    CHECK(n.completed&&n.completed_iterations==1&&n.baseline_added==1&&n.alternatives_added==4&&n.public_add_attempts==5&&n.status.nodes==14&&n.status.edges==29&&
      n.reserved_bytes==reserved+o.controller_bytes+p.source_bytes+p.initial_tree_bytes+o.working_bytes+2*o.output_bytes+16*mib+(lanes>1?lanes*20*mib:0)&&
      n.initial.preparation.minimum_mutations==6&&n.initial.preparation.minimum_trees==1&&n.initial.rows[0].score==6&&!n.initial.rows[0].ua_score&&
      r.evaluation_complete&&r.captured&&r.partition_prefix&&r.evaluated[0]==6&&r.negative[0]==6&&r.selected_count[0]==4&&r.queries==6&&
      r.evaluation_batches_attempted==calls&&r.evaluation_batches_verified==calls&&r.evaluation_batches_completed==calls&&
      c.phase.jobs[0].search.pairs==56&&c.phase.jobs[0].search.scored_pairs==56&&c.phase.jobs[0].search.query_count==57&&
      c.baseline_added==1&&c.alternatives_added==4&&c.replay_batches_attempted==imports&&c.replay_batches_verified==imports&&c.replay_batches_completed==imports);
    for(unsigned k=0;k<4;++k){const auto& selected=r.selected[0][k];CHECK(selected.move.candidate_index==indices[k]&&selected.move.src==sources[k]&&selected.move.dst==destinations[k]&&
      selected.move.score==5&&!selected.move.ua_score&&selected.parsimony_delta==-1&&selected.cost==-3&&selected.novel_partitions==2);}
    CHECK(r.cost_last[0].complete&&r.cost_last[0].query.novel_partitions==2&&r.cost_last[0].parsimony_delta==-1&&r.cost_last[0].cost==-3&&
      r.evaluation_last.jobs[0].selected.candidate_index==55&&r.evaluation_last.jobs[0].selected.src==9&&r.evaluation_last.jobs[0].selected.dst==8&&
      c.last.jobs[0].selected.candidate_index==39&&c.last.jobs[0].assignment.added&&c.last.jobs[0].rolled_back);
    wave(r,lanes,6,2,2,12,0,0);if(lanes>1)for(unsigned i=0;i<2;++i){const auto& last=r.evaluation_waves.last[i];CHECK(last.replay.selected.candidate_index==indices[4+i]&&
      last.replay.selected.src==sources[4+i]&&last.replay.selected.dst==destinations[4+i]&&last.replay.assignment.nodes==11&&last.replay.assignment.edges==10&&
      last.replay.assignment.score==5&&!last.replay.assignment.ua_score&&last.term.query.novel_partitions==2&&last.term.cost==-3&&last.working.node_slots==11&&last.working.edge_slots==12);}
    const auto trials=lanes==1?66u:56u;CHECK(c.phase.jobs[0].working.trial_started==trials&&c.phase.jobs[0].working.trial_rolled_back==trials&&!c.phase.jobs[0].working.trial_committed&&
      c.phase.jobs[0].working.node_slots==10+trials&&c.phase.jobs[0].working.edge_slots==9+3*trials&&!n.initial_source.current_bytes&&!n.initial_trees[0].current_bytes&&
      w.object_count()==16&&main.current()==current&&w.reserved_bytes()==reserved&&unchanged(frozen,*source));
    history(n.merge,6,64,58,45,29);closed(r);const auto expected=star(2);source_free(w,h,held,directory,&expected,nullptr,6,64,58,45,29,e);
  }CHECK(!main.current());}
void inspect(larch3::workspace& w,larch3::merger_handle h,memory_budget& main,uint64_t next,error& e){const auto current=main.current(),allocations=main.allocation_count(),copies=main.tracked_copy_bytes(),reserved=w.reserved_bytes();
  larch3::resident_merger_optimize_status_report s{};REQUIRE(w.inspect_merger_automatic(h,s,e));const auto& p=s.state.operation;const auto& policy=p.rounds.radii.scoring;const auto& a=s.state.progress;
  CHECK(s.initialized&&!s.stale&&s.ready&&s.usable&&s.state.start==12&&s.state.count==1&&p.total_iterations==2&&p.rounds.patience==4&&p.rounds.radii.refresh_whole&&
    policy.parsimony_coefficient==0&&policy.novelty_coefficient==1&&policy.max_moves==1&&policy.delta_ceiling==-1&&policy.evaluation_lanes==4&&
    policy.evaluation_work_bytes==4*mib&&policy.evaluation_output_bytes==16*mib&&policy.query_bytes==16*mib&&policy.scan_lanes==4&&
    a.next_iteration==next&&a.terminal==(next==2)&&!a.failed&&a.objective_observed&&a.best_observed_objective==(next==1?5u:4u)&&!a.idle_iterations&&!a.pending_resume&&
    a.attempted_iterations==next&&a.completed_iterations==next&&a.public_add_attempts==2*next&&!a.patience_triggered&&a.iteration_limit_reached==(next==2)&&
    s.current_revision==a.mutation_revision&&main.current()==current&&main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies&&w.reserved_bytes()==reserved);}
void rejected_refresh(const char* path,const char* directory){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options(4)};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.h[0],e);REQUIRE(source);
    fitch_test::frozen frozen{*source};const auto current=main.current(),reserved=w.reserved_bytes();larch3::automatic_run_options p{};p.total_iterations=2;p.rounds=normal(4);
    p.rounds.radii.scoring=scoring(4,0,1,1);p.rounds.radii.scoring.scan_lanes=4;p.rounds.root_policy=mutation_record_root_policy::exclude_ua;p.rounds.radii.max_stages=2;
    p.rounds.radii.refresh_whole=true;p.rounds.radii.refresh_seed=1979;p.rounds.radii.refresh_source_bytes=32*mib;
    larch3::resident_merger_auto_chunk_report r{};
    for(uint64_t iteration=0;iteration<2;++iteration){if(!iteration)REQUIRE(w.begin_merger_automatic(h,12,p,r,e));else REQUIRE(w.step_merger_automatic(h,1,r,e));
      const auto& n=r.work.rounds;const auto& ladder=n.last;const auto& detail=ladder.last;const auto& refresh=ladder.last_refresh;const auto& row=refresh.rows[0];const auto start=12+2*iteration;
      CHECK(r.admitted&&r.completed&&r.first_iteration==iteration&&r.run_completed==bool(iteration)&&r.chunk_limit_reached==!iteration&&
        n.completed_iterations==1&&n.baseline_added==2&&!n.alternatives_added&&n.public_add_attempts==2&&n.refresh_completed==1&&
        n.iterations[0].iteration==iteration&&n.iterations[0].start==start&&n.iterations[0].observed_pre_iteration_objective==(iteration?4u:5u)&&
        n.iterations[0].initial_sampled_mutations[0]==(iteration?4u:5u)&&n.iterations[0].initial_score[0]==4&&!n.iterations[0].initial_ua_score[0]&&
        ladder.refresh_attempts==1&&ladder.refresh_completed==1&&ladder.source_generation[0]==1&&ladder.working_initializations[0]==2&&ladder.temporary_initializations[0]==1&&
        ladder.stages[0].evaluated==2&&ladder.stages[0].novelty_queries==2&&!ladder.stages[0].negative&&!ladder.stages[0].selected&&ladder.stages[0].evaluation_batches==1&&
        ladder.stages[1].evaluated==3&&ladder.stages[1].novelty_queries==3&&!ladder.stages[1].negative&&!ladder.stages[1].selected&&ladder.stages[1].evaluation_batches==1&&
        ladder.stages[0].source_generation[0]==0&&ladder.stages[1].source_generation[0]==1&&ladder.stages[0].initial_node_slots[0]==10&&ladder.stages[1].initial_node_slots[0]==10&&
        detail.evaluation_complete&&detail.evaluated[0]==3&&!detail.negative[0]&&!detail.selected_count[0]&&detail.queries==3&&detail.cost_last[0].cost==3&&
        detail.cost_last[0].query.novel_partitions==3&&detail.common.phase.jobs[0].id==start&&!detail.common.phase.jobs[0].working.trial_started&&
        refresh.attempted&&refresh.complete&&refresh.generation==1&&refresh.snapshot.nodes==14&&refresh.snapshot.edges==19&&refresh.snapshot.mutations==15&&
        refresh.preparation.minimum_mutations==4&&refresh.preparation.minimum_mutations_including_ua==4&&refresh.preparation.minimum_trees==1&&
        row.id==start+1&&row.generation==1&&row.assigned&&row.controlled&&row.score==4&&!row.ua_score&&row.sampling.selected_mutations==4&&!row.sampling.rng_draws&&
        !n.initial_source.current_bytes&&!n.initial_trees[0].current_bytes&&!ladder.refresh_source.current_bytes);
      CHECK(detail.shortlist_applied&&detail.shortlist_limit==3&&detail.eligible_candidates[0]==6&&detail.shortlisted_candidates[0]==3&&
        detail.evaluation_last.rank==2&&detail.evaluation_last.jobs[0].selected.candidate_index==11);
      constexpr uint64_t last_indices[]{12,10,11},last_costs[]{3,2,3};for(unsigned i=0;i<3;++i)CHECK(detail.evaluation_waves.last[i].replay.selected.candidate_index==last_indices[i]&&detail.evaluation_waves.last[i].term.cost==int64_t(last_costs[i]));
      wave(detail,4,5,2,3,start,1,1);closed(detail);inspect(w,h,main,iteration+1,e);
      const auto baselines=2*(iteration+1);history(n.merge,1+baselines,11+10*baselines,12+9*baselines,9*baselines-3,9*baselines-7);
      CHECK(w.object_count()==16&&main.current()==current&&w.reserved_bytes()==reserved&&unchanged(frozen,*source));}
    const auto expected=ac::prefix(0);source_free(w,h,held,directory,nullptr,&expected,5,51,48,33,29,e);
  }CHECK(!main.current());}
bool assigned(larch3::workspace& w,const char* path,inventory& held,larch3::object_handle& tree,error& e){larch3::object_handle source{},raw{},out[4]{};
  if(!load(w,"source",path,held,source,e)||!w.sample("raw",source,1979,12,raw,e))return false;held.h[held.count++]=raw;
  const larch3::resident_fitch_request request{raw,"assigned"};larch3::resident_fitch_report r{};if(!w.fitch_trees(&request,1,out,r,e))return false;
  tree=out[0];held.h[held.count++]=tree;return true;}
void proper(const char* const* paths,const char* directory){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options(4)};inventory held{};larch3::object_handle c{},g{},tree{};REQUIRE(load(w,"baseC",paths[2],held,c,e)&&load(w,"baseG",paths[3],held,g,e));
    larch3::merger_handle h{};larch3::resident_merger_begin_report begin{};larch3::resident_merger_add_report add{};
    REQUIRE(w.begin_merger("builder",c,h,begin,e)&&w.add_merger(h,g,add,e)&&assigned(w,paths[4],held,tree,e)&&fill(w,paths[2],held,e));const auto* source=w.graph_view(tree,e);REQUIRE(source);
    fitch_test::frozen frozen{*source};const auto current=main.current(),reserved=w.reserved_bytes();auto policy=scoring(2,1,-1,1);policy.delta_ceiling=0;
    const larch3::automatic_clade_options selection{.iteration=1,.switch_after=1,.min_leaves=3,.max_leaves=3,.selection_seed=1979,.radius=3,.pair_cap=16};
    larch3::resident_merger_auto_best_report r{};REQUIRE(w.collect_merger_auto_best(h,&tree,1,12,selection,policy,r,e));const auto& row=r.common.rows[0];
    CHECK(r.evaluation_complete&&r.evaluated[0]==4&&r.negative[0]==4&&r.selected_count[0]==1&&r.queries==4&&r.evaluation_batches_attempted==2&&r.evaluation_batches_verified==2&&r.evaluation_batches_completed==2&&
      r.selected[0][0].move.candidate_index==2&&r.selected[0][0].move.src==3&&r.selected[0][0].move.dst==5&&!r.selected[0][0].move.score&&!r.selected[0][0].move.ua_score&&
      r.selected[0][0].novel_partitions==2&&r.selected[0][0].cost==-2&&row.proper&&!row.whole&&row.extracted&&row.validated&&row.boundary_entries==1&&
      row.selection.selected_node==2&&row.selection.selected_leaves==3&&!row.selection.rng_draws&&!r.common.baseline_score[0].score&&!r.common.baseline_score[0].ua_score&&
      r.common.fragment_baselines_added==1&&r.common.fragment_alternatives_added==1&&!r.common.whole_baselines_added&&!r.common.whole_alternatives_added&&
      r.common.merge.fragment_calls==2&&r.common.merge.fragment_context_attachments==4&&r.common.status.nodes==13&&r.common.status.edges==22&&
      main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));
    wave(r,2,4,2,2,12,0,0);closed(r);history(r.common.merge,2,16,14,12,4);const auto expected=wb::proper_expected();source_free(w,h,held,directory,&expected,nullptr,2,16,14,12,4,e);
  }CHECK(!main.current());}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-evaluation-waves-XXXXXX";if(!mkdtemp(directory))return 1;char paths[5][512]{};const char* names[5]{};
  for(unsigned i=0;i<5;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);names[i]=paths[i];memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    const bool emitted=i==1?ac::ct::emit(g,{.memory=&memory},e):fc::emit(i==0?star():i==2?wb::proper_base(1):i==3?wb::proper_base(2):wb::proper_source(),g,{.memory=&memory},e);
    if(!emitted||!save_native(g,paths[i],writer,e))return 1;}
  stars(paths[0],directory,1,1);stars(paths[0],directory,4,4);rejected_refresh(paths[1],directory);proper(names,directory);
  for(auto path:names)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("independent six-recipe evaluation waves preserve frozen novelty, ordered K4, refresh and fixed-UA ownership");return failures?1:0;}
