#include "optimizer_all_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/sampling_view.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace oa=optimizer_all_test;namespace ac=all_collect_test;
namespace wr=weighted_radii_test;namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};
void check(bool good,int line){if(!good){fprintf(stderr,"automatic ALL science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
struct inventory{larch3::object_handle held[16]{};};
struct ledger{uint64_t current{},peak{},allocations{},copies{};};
ledger observe(const memory_budget& b){return {b.current(),b.peak(),b.allocation_count(),b.tracked_copy_bytes()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies;}
bool unchanged(const fitch_test::frozen& saved,const graph& g){bool equal=saved.count==fitch_test::frozen::size(g);
  if(equal)saved.transfer(g,nullptr,equal);return equal&&saved.live==g.memory->current()&&
    !memcmp(&saved.metrics,&g.metrics,sizeof(saved.metrics))&&!memcmp(&saved.genomes,&g.genome_storage.metrics(),sizeof(saved.genomes));}
larch3::workspace_options options(storage_backend storage,unsigned workers){auto o=larch3_test::options(storage,workers);o.aggregate_bytes=2048*mib;return o;}
larch3::automatic_round_options policy(unsigned workers,unsigned stages,bool refresh=false){
  larch3::automatic_round_options p{};p.move_policy=larch3::automatic_move_policy::all_profitable;
  p.sample_seed=1979;p.source_bytes=p.initial_tree_bytes=32*mib;p.max_iterations=1;p.patience=4;
  p.selection={.iteration=7,.switch_after=100,.min_leaves=2,.max_leaves=8,.selection_seed=1979,.radius=2,.pair_cap=64};
  p.radii.max_stages=stages;p.radii.refresh_whole=refresh;p.radii.refresh_seed=1979;p.radii.refresh_source_bytes=32*mib;
  p.radii.scoring.delta_ceiling=-1;p.radii.scoring.max_moves=0;p.radii.scoring.query_bytes=0;p.radii.scoring.scan_lanes=workers;return p;}
bool fill(larch3::workspace& w,const char* path,inventory& held,error& e){
  for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);if(!w.load(name,path,held.held[i],e))return false;}return w.object_count()==16;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& merger,inventory& held,error& e){
  larch3::object_handle input{};larch3::resident_merger_begin_report r{};
  return w.load("input",path,input,e)&&w.begin_merger("builder",input,merger,r,e)&&w.drop_graph(input,e)&&fill(w,path,held,e);}
void weighted_zero(const larch3::resident_merger_auto_best_report& r){
  CHECK(!r.evaluation_complete&&!r.captured&&!r.partition_prefix&&!r.queries&&!r.evaluation_batches_attempted&&
    !r.evaluation_batches_verified&&!r.evaluation_batches_completed&&!r.evaluation_last.eligible);
  for(unsigned i=0;i<4;++i){CHECK(!r.evaluated[i]&&!r.negative[i]&&!r.selected_count[i]&&!r.cost_last[i].attempted&&
      !r.query[i].current_bytes&&!r.query[i].peak_bytes&&!r.query[i].allocations);
    for(const auto& selected:r.selected[i])CHECK(selected.move.candidate_index==spr_no_id&&selected.move.src==spr_no_id&&
      selected.move.dst==spr_no_id&&selected.move.lca==spr_no_id&&!selected.move.score&&!selected.move.ua_score&&
      !selected.parsimony_delta&&!selected.cost&&!selected.novel_partitions);}}
void retired(const larch3::resident_merger_auto_rounds_report& r,uint64_t count){const auto& last=r.last.last;const auto& c=last.common;
  CHECK(!r.initial_source.current_bytes&&!r.last.refresh_source.current_bytes&&!c.controller.current_bytes&&
    !last.parallel.working.current_bytes&&!last.parallel.scoring.current_bytes&&!last.verification.scoring.current_bytes&&!last.generation.scoring.current_bytes);
  for(uint64_t i=0;i<count;++i)CHECK(!r.initial_trees[i].current_bytes&&!c.extracted[i].current_bytes&&!c.working[i].current_bytes&&!c.assigned[i].current_bytes);
  weighted_zero(last);}
void source_free(larch3::workspace& w,larch3::merger_handle merger,const inventory& held,const char* directory,
                 const ac::projection* expected,const fc::model* proper,error& e){
  static uint64_t sequence{};char saved[600]{};snprintf(saved,sizeof saved,"%s/owned-%llu.pb",directory,static_cast<unsigned long long>(sequence++));
  for(auto h:held.held)REQUIRE(w.drop_graph(h,e));CHECK(!w.object_count());
  larch3::object_handle output{},restored{};larch3::resident_merger_prepared_publish_report p{};larch3::resident_merger_retire_report retired{};
  REQUIRE(w.publish_merger_prepared("owned",merger,output,p,e)&&w.retire_merger(merger,retired,e));CHECK(!retired.released.current_bytes);
  memory_budget scratch{16*mib},writer{8*mib};const auto* g=w.graph_view(output,e);REQUIRE(g);
  const auto science=[&](const graph& graph){return proper?wr::science(graph,*proper,scratch,e):expected&&ac::science(graph,*expected)&&
      validate_semantics(graph,{.memory=&scratch},e)&&validate_semantics_dense(graph,{.memory=&scratch},e);};
  CHECK(science(*g));sampling_consumer_metrics before{},after{};native_save_metrics encoded{};
  REQUIRE(consume_graph(*g,before,e)&&w.save_graph(output,saved,writer,e,encoded)&&w.load("restored",saved,restored,e)&&w.drop_graph(output,e));
  g=w.graph_view(restored,e);REQUIRE(g);CHECK(science(*g));REQUIRE(consume_graph(*g,after,e));
  CHECK(before.nodes==after.nodes&&before.edges==after.edges&&before.mutations==after.mutations&&before.alleles==after.alleles&&
    before.leaves==after.leaves&&before.samples==after.samples&&before.genome_entries==after.genome_entries&&
    encoded.nodes==g->nodes.size()&&encoded.edges==g->edges.size()&&encoded.mutations==g->mutations.size()&&encoded.encoded_bytes==encoded.bytes_written&&
    !writer.current()&&!scratch.current()&&!unlink(saved));}
void literals(){
  static_assert(larch3::automatic_round_options{}.move_policy==larch3::automatic_move_policy::weighted_best);
  oa::trajectory one{},fixed{},refresh{};REQUIRE(oa::ladder(false,1,one)&&oa::ladder(false,3,fixed)&&oa::ladder(true,3,refresh));
  CHECK(one.pre_objective==5&&one.baselines==1&&one.alternatives==2&&!one.refreshes&&one.output.nodes==17&&one.output.count==26&&one.output.mutations==18);
  CHECK(fixed.baselines==3&&fixed.alternatives==14&&!fixed.refreshes&&oa::same(fixed.output,ac::prefix(6))&&
    fixed.output.nodes==25&&fixed.output.count==46&&fixed.output.mutations==28);
  constexpr uint64_t pairs[]{20,32,32},valid[]{12,24,24},profit[]{2,6,6};
  for(unsigned s=0;s<3;++s)CHECK(fixed.stages[s].radius==(uint64_t{2}<<s)&&fixed.stages[s].baseline==4&&!fixed.stages[s].ua&&
    fixed.stages[s].pairs==pairs[s]&&fixed.stages[s].valid==valid[s]&&fixed.stages[s].profitable==profit[s]);
  CHECK(fixed.stages[0].moves[0].index==6&&fixed.stages[0].moves[0].src==4&&fixed.stages[0].moves[0].dst==7&&
    fixed.stages[0].moves[1].src==7&&fixed.stages[0].moves[1].dst==4);
  for(unsigned s=1;s<3;++s)for(unsigned k=0;k<6;++k)CHECK(fixed.stages[s].moves[k].src==ac::order[k].src&&
    fixed.stages[s].moves[k].dst==ac::order[k].dst&&fixed.stages[s].moves[k].score==ac::order[k].score);
  CHECK(refresh.baselines==3&&refresh.alternatives==4&&refresh.refreshes==2&&refresh.output.nodes==19&&refresh.output.count==31&&refresh.output.mutations==20&&
    oa::same(refresh.output,oa::refresh_expected())&&refresh.stages[0].baseline==4&&refresh.stages[1].baseline==3&&refresh.stages[2].baseline==2&&
    refresh.stages[0].profitable==2&&refresh.stages[1].profitable==2&&!refresh.stages[2].profitable);
  uint64_t worlds{};CHECK(oa::minimum(fixed.output,&worlds)==2&&worlds==8&&oa::minimum(refresh.output)==2);
  // ALL keeps six original directed alternatives, including the fifth which
  // duplicates the first topology and lowers its c-edge weight7 to1.
  const auto a=ac::endpoint(0),b=ac::endpoint(4);CHECK(a.nodes==b.nodes&&a.count==b.count&&a.mutations==b.mutations);
  CHECK(ac::prefix(4).nodes==23&&ac::prefix(4).count==41&&ac::prefix(4).mutations==25&&!oa::same(ac::prefix(4),fixed.output));
  oa::rf::named_tree raw{},assigned{};REQUIRE(oa::minimum_tree(fixed.output,raw)&&oa::rf::canonical_fitch(raw,assigned));
  uint64_t score{},ua{};int32_t bases[oa::wt::capacity][3]{};CHECK(assigned.tree.score(score,ua,bases)&&score==2&&!ua);
  oa::wt::pair later[oa::wt::pair_capacity]{};size_t count{};
  for(unsigned s=0;s<2;++s){REQUIRE(assigned.tree.enumerate(uint64_t{2}<<s,later,count));for(uint64_t i=0;i<count;++i)CHECK(!later[i].valid||later[i].score>=2);}}
void ladder(const char* path,const char* directory,storage_backend storage,unsigned workers,uint64_t count,unsigned stages,bool refresh,bool counted=false){
  oa::trajectory expected{};REQUIRE(oa::ladder(refresh,stages,expected));memory_budget main{64*mib};error e{};auto o=options(storage,workers);
  {larch3::workspace w{main,o};larch3::merger_handle merger{};inventory held{};REQUIRE(open(w,path,merger,held,e));
    const auto* input=w.graph_view(held.held[0],e);REQUIRE(input);fitch_test::frozen saved{*input};const auto current=main.current(),reservation=w.reserved_bytes();
    auto p=policy(workers,stages,refresh);if(counted)p.sampling_policy=minimum_sampling_policy::full_minimum_trees;
    larch3::resident_merger_auto_rounds_report r{};REQUIRE(w.collect_merger_auto_rounds(merger,12,size_t(count),p,r,e));
    CHECK(r.attempted&&r.completed&&!r.cancelled&&r.problem==errc::none&&r.operation.move_policy==larch3::automatic_move_policy::all_profitable&&
      r.completed_iterations==1&&r.attempted_iterations==1&&r.iteration_limit_reached&&!r.patience_triggered&&r.observed_pre_iteration_objective==5&&
      r.best_observed_objective==5&&!r.idle_iterations&&r.baseline_added==stages*count&&r.alternatives_added==expected.alternatives*count&&
      r.public_add_attempts==(stages+expected.alternatives)*count&&r.completed_stages==stages&&r.refresh_completed==expected.refreshes);
    const auto& radii=r.last;const auto& details=radii.last;const auto& c=details.common;const auto& last=expected.stages[stages-1];
    CHECK(r.initial.preparation.prepared&&r.initial.preparation.minimum_mutations==5&&r.initial.preparation.minimum_trees==uint64_t(counted)&&
      r.initial.preparation.count_scope==(counted?tree_count_scope::minimum:tree_count_scope::none)&&
      r.initial.sampling.submitted==count&&r.initial.sampling.succeeded==count&&r.initial.assignment.succeeded==count&&
      radii.completed_stages==stages&&radii.refresh_completed==expected.refreshes&&radii.baseline_added==stages*count&&
      radii.alternatives_added==expected.alternatives*count&&radii.stage_limit_reached==(stages<3)&&radii.radius_bound_reached==(stages==3)&&
      c.phase.radius==last.radius&&!c.phase.max_moves&&c.baseline_added==count&&c.alternatives_added==last.profitable*count&&
      c.replay_batches_attempted==last.profitable&&c.replay_batches_verified==last.profitable&&c.replay_batches_completed==last.profitable&&
      c.status.nodes==expected.output.nodes&&c.status.edges==expected.output.count&&c.phase.search.succeeded>0);
    for(unsigned s=0;s<stages;++s){const auto& t=radii.stages[s];const auto& want=expected.stages[s];
      CHECK(t.attempted&&t.completed&&!t.cancelled&&t.index==s&&t.radius==want.radius&&t.active_count==count&&
        t.pairs==want.pairs*count&&t.scored_pairs==want.valid*count&&t.scan_queries==(want.valid+1)*count&&
        t.baseline_added==count&&t.alternatives_added==want.profitable*count&&t.public_add_attempts==(1+want.profitable)*count&&
        t.import_batches==want.profitable&&!t.evaluation_batches&&!t.evaluated&&!t.negative&&!t.selected&&!t.novelty_queries&&!t.partition_prefix);
      for(uint64_t i=0;i<count;++i)CHECK(t.active[i]&&t.source_generation[i]==(refresh?s:0)&&
        t.final_node_slots[i]-t.initial_node_slots[i]==want.profitable+(workers==1?want.valid:0));}
    for(uint64_t i=0;i<count;++i){const auto& initial=r.initial.rows[i];const auto& search=c.phase.jobs[i].search;
      CHECK(initial.id==12+i&&initial.sampling.selected_mutations==5&&!initial.sampling.rng_draws&&initial.score==4&&!initial.ua_score&&
        c.phase.jobs[i].id==12+i&&c.phase.jobs[i].search_status==sampling_job_status::succeeded&&search.complete&&!search.incomplete&&
        search.baseline_score==last.baseline&&!search.baseline_ua_score&&search.pairs==last.pairs&&search.scored_pairs==last.valid&&
        search.profitable_pairs==last.profitable&&search.ranked_moves==last.profitable&&c.alternatives_added_per_row[i]==last.profitable&&
        c.rows[i].whole&&c.rows[i].before_switch&&!c.rows[i].proper&&!c.rows[i].tree.owner&&!c.sources[i].owner&&
        radii.depth[i]==4&&radii.radius_bound[i]==8&&radii.source_generation[i]==expected.refreshes&&
        radii.working_initializations[i]==1+expected.refreshes&&radii.temporary_initializations[i]==expected.refreshes);
      CHECK(!c.phase.jobs[i].working.trial_committed&&c.phase.jobs[i].working.trial_started==c.phase.jobs[i].working.trial_rolled_back);
      if(last.profitable)CHECK(c.last.rank==last.profitable-1&&c.last.jobs[i].eligible&&c.last.jobs[i].begun&&c.last.jobs[i].rolled_back&&
        c.last.jobs[i].selected.candidate_index==last.last_index&&c.last.jobs[i].selected.src==last.last_src&&
        c.last.jobs[i].selected.dst==last.last_dst&&c.last.jobs[i].selected.score==last.last_score&&c.last.jobs[i].assignment.added);
      if(refresh){const auto& row=radii.last_refresh.rows[i];CHECK(row.id==12+expected.refreshes*count+i&&row.generation==expected.refreshes&&
        row.assigned&&row.initialized&&row.controlled&&row.score==(expected.refreshes==1?3u:2u)&&!row.sampling.rng_draws&&
        radii.private_whole_source[i]&&radii.retired_work[i].generations==expected.refreshes&&radii.retired_work[i].trial_rolled_back);}}
    const uint64_t imports=(stages+expected.alternatives)*count,graphs=1+imports;
    CHECK(r.merge.graphs_added==graphs&&r.merge.add_successes==graphs&&r.merge.source_nodes==11+10*imports&&r.merge.source_edges==12+9*imports&&
      r.merge.duplicate_nodes==r.merge.source_nodes-graphs-(expected.output.nodes-1)&&r.merge.duplicate_edges==r.merge.source_edges-expected.output.count&&
      w.object_count()==16&&main.current()==current&&w.reserved_bytes()==reservation&&unchanged(saved,*input));
    if(workers>1)CHECK(details.parallel.lanes==workers&&details.parallel.attempted_scans==stages*count&&details.parallel.completed_scans==stages*count&&
      details.parallel.submitted&&details.parallel.submitted==details.parallel.succeeded&&!details.parallel.failed&&!details.parallel.cancelled&&
      details.parallel.working.allocations&&details.parallel.scoring.allocations);
    else CHECK(!details.parallel.lanes&&!details.parallel.attempted_scans);
    retired(r,count);source_free(w,merger,held,directory,&expected.output,nullptr,e);
  }CHECK(!main.current());}
void top4(const char* path,const char* directory){memory_budget main{64*mib};error e{};auto o=options(storage_backend::chain,1);
  {larch3::workspace w{main,o};larch3::merger_handle merger{};inventory held{};REQUIRE(open(w,path,merger,held,e));
    larch3::resident_merger_collect_report r{};REQUIRE(w.collect_merger(merger,1979,12,1,3,28,4,r,e));
    CHECK(r.completed&&r.max_moves==4&&r.alternatives_added==4&&r.status.nodes==23&&r.status.edges==41);
    const auto expected=ac::prefix(4);source_free(w,merger,held,directory,&expected,nullptr,e);
  }CHECK(!main.current());}
void continuation(const char* path,const char* directory,storage_backend storage,unsigned workers,bool resident){
  memory_budget main{64*mib};error e{};auto o=options(storage,workers);
  {larch3::workspace w{main,o};larch3::merger_handle merger{};inventory held{};REQUIRE(open(w,path,merger,held,e));
    auto p=policy(workers,2);p.patience=1;p.max_iterations=1;larch3::automatic_run_options operation{};operation.rounds=p;operation.total_iterations=4;
    larch3::automatic_run_state state{};const auto current=main.current(),reservation=w.reserved_bytes();
    for(unsigned call=0;call<2;++call){larch3::resident_merger_auto_chunk_report r{};
      if(resident){REQUIRE(call?w.step_merger_automatic(merger,2,r,e):w.begin_merger_automatic(merger,12,operation,r,e));}
      else{operation.rounds.max_iterations=call?2:1;REQUIRE(w.collect_merger_auto_chunk(merger,12,1,operation,state,r,e));}
      const auto& rounds=r.work.rounds;const uint64_t first=call?1:0,iterations=call?2:1,done=first+iterations;
      CHECK(r.admitted&&r.completed&&!r.cancelled&&r.first_iteration==first&&r.before.next_iteration==first&&r.after.next_iteration==done&&
        r.after.public_add_attempts==10+2*(done-1)&&r.after.completed_iterations==done&&r.after.best_observed_objective==(call?2u:5u)&&
        r.after.idle_iterations==uint64_t(call)&&r.after.patience_triggered==bool(call)&&r.after.terminal==bool(call)&&r.run_completed==bool(call)&&
        r.chunk_limit_reached==!call&&!r.after.iteration_limit_reached&&!r.after.failed&&rounds.completed_iterations==iterations);
      for(uint64_t i=0;i<iterations;++i){const auto global=first+i;const auto& t=rounds.iterations[i];
        CHECK(t.completed&&t.iteration==global&&t.start==12+2*global&&t.selection_iteration==7+global&&
          t.observed_pre_iteration_objective==(global?2u:5u)&&t.initial_sampled_mutations[0]==(global?2u:5u)&&t.initial_score[0]==(global?2u:4u)&&
          t.baseline_added==2&&t.alternatives_added==(global?0u:8u)&&t.public_add_attempts==(global?2u:10u)&&
          t.idle_iterations==uint64_t(global==2)&&!t.refresh_completed);}
      CHECK(rounds.status.nodes==25&&rounds.status.edges==46&&rounds.merge.graphs_added==1+10+2*(done-1)&&
        rounds.merge.source_nodes==11+10*(10+2*(done-1))&&rounds.merge.source_edges==12+9*(10+2*(done-1))&&
        w.object_count()==16&&main.current()==current&&w.reserved_bytes()==reservation);retired(rounds,1);
      if(resident){const auto before=observe(main);larch3::resident_merger_optimize_status_report status{};
        REQUIRE(w.inspect_merger_automatic(merger,status,e));CHECK(status.initialized&&status.ready&&status.usable&&!status.stale&&
          status.state.operation.rounds.move_policy==larch3::automatic_move_policy::all_profitable&&status.state.progress.next_iteration==done&&
          status.state.progress.terminal==bool(call)&&status.state.progress.mutation_revision==status.current_revision&&same(before,observe(main)));}}
    state={};const auto expected=ac::prefix(6);source_free(w,merger,held,directory,&expected,nullptr,e);
  }CHECK(!main.current());}
void proper(const char* cpath,const char* gpath,const char* directory,storage_backend storage,unsigned workers){
  memory_budget main{64*mib};error e{};auto o=options(storage,workers);
  {larch3::workspace w{main,o};larch3::object_handle c{},g{};larch3::merger_handle merger{};
    larch3::resident_merger_begin_report began{};larch3::resident_merger_add_report added{};inventory held{};
    REQUIRE(w.load("C",cpath,c,e)&&w.load("G",gpath,g,e)&&w.begin_merger("builder",c,merger,began,e)&&
      w.add_merger(merger,g,added,e)&&w.drop_graph(c,e)&&w.drop_graph(g,e)&&fill(w,cpath,held,e));
    auto p=policy(workers,1,true);p.selection.iteration=0;p.selection.switch_after=1;p.selection.min_leaves=p.selection.max_leaves=3;
    p.max_iterations=2;p.patience=4;p.selection.pair_cap=16;const auto current=main.current(),reservation=w.reserved_bytes();
    larch3::resident_merger_auto_rounds_report r{};REQUIRE(w.collect_merger_auto_rounds(merger,12,1,p,r,e));const auto& cfinal=r.last.last.common;
    CHECK(r.completed&&r.completed_iterations==2&&r.iteration_limit_reached&&!r.patience_triggered&&r.observed_pre_iteration_objective==1&&
      r.best_observed_objective==1&&r.idle_iterations==1&&r.baseline_added==2&&!r.alternatives_added&&!r.refresh_completed&&
      r.iterations[0].selection_iteration==0&&r.iterations[1].selection_iteration==1&&r.iterations[0].initial_score[0]==1&&
      r.iterations[1].initial_score[0]==1&&r.iterations[1].initial_ua_score[0]==1&&cfinal.rows[0].proper&&!cfinal.rows[0].whole&&
      cfinal.rows[0].boundary_entries==1&&cfinal.rows[0].validated&&cfinal.rows[0].selection.selected_node==2&&
      cfinal.rows[0].selection.selected_leaves==3&&!cfinal.rows[0].selection.rng_draws&&cfinal.fragment_baselines_added==1&&
      !cfinal.whole_baselines_added&&!cfinal.baseline_score[0].score&&!cfinal.baseline_score[0].ua_score&&
      !cfinal.phase.jobs[0].search.ranked_moves&&!cfinal.replay_batches_attempted&&!r.last.refresh_attempts&&
      r.status.nodes==9&&r.status.edges==10&&r.merge.graphs_added==3&&r.merge.fragment_calls==1&&r.merge.fragment_context_attachments==2&&
      r.merge.source_nodes==24&&r.merge.source_edges==21&&w.object_count()==16&&main.current()==current&&w.reserved_bytes()==reservation);
    retired(r,1);const auto expected=oa::proper_expected();source_free(w,merger,held,directory,nullptr,&expected,e);
  }CHECK(!main.current());}
} // namespace
int main(){
  literals();char directory[]="/tmp/ogi-optimizer-all-XXXXXX";if(!mkdtemp(directory))return 1;char paths[3][512]{};
  for(unsigned i=0;i<3;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget memory{32*mib},writer{8*mib};graph source{};error e{};
    const bool emitted=i?fc::emit(oa::proper_source(i),source,{.memory=&memory},e):ac::ct::emit(source,{.memory=&memory},e);
    if(!emitted||!save_native(source,paths[i],writer,e))return 1;}
  ladder(paths[0],directory,storage_backend::chain,1,1,1,false);
  ladder(paths[0],directory,storage_backend::chain,1,1,3,false);
  ladder(paths[0],directory,storage_backend::cdra,4,4,2,false,true);
  ladder(paths[0],directory,storage_backend::chain,1,1,3,true);
  ladder(paths[0],directory,storage_backend::cdra,4,4,3,true,true);
  top4(paths[0],directory);
  continuation(paths[0],directory,storage_backend::chain,1,false);
  continuation(paths[0],directory,storage_backend::cdra,4,true);
  proper(paths[1],paths[2],directory,storage_backend::chain,1);
  proper(paths[1],paths[2],directory,storage_backend::cdra,4);
  for(const auto* path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));
  if(!failures)puts("native automatic ALL two/six directed imports, literal25/46/28, strict journals, refresh/proper/chunks/full-slot/source-free P1P4 science pass");
  return failures?1:0;
}
