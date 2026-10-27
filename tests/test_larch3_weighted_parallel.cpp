#include "weighted_refresh_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace wb=weighted_best_test;namespace wr=weighted_radii_test;namespace rf=weighted_refresh_test;
namespace wt=radius_walk_test;namespace cp=checkpoint_test;namespace ac=all_collect_test;namespace fc=final_context_test;
namespace {
int failures{};void check(bool good,int line){if(!good){fprintf(stderr,"parallel weighted science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
constexpr uint64_t mib=uint64_t{1}<<20;
struct inventory{larch3::object_handle h[16]{};size_t count{};void add(larch3::object_handle x){h[count++]=x;}};
bool load(larch3::workspace& w,const char* name,const char* path,inventory& held,larch3::object_handle& h,error& e){
  if(!w.load(name,path,h,e))return false;held.add(h);return true;}
bool assigned(larch3::workspace& w,const char* path,inventory& held,larch3::object_handle& tree,error& e){
  larch3::object_handle source{},raw{},out[4]{};if(!load(w,"source",path,held,source,e)||!w.sample("raw",source,1979,12,raw,e))return false;
  held.add(raw);const larch3::resident_fitch_request request{raw,"assigned"};larch3::resident_fitch_report r{};
  if(!w.fitch_trees(&request,1,out,r,e))return false;tree=out[0];held.add(tree);return true;}
bool fill(larch3::workspace& w,const char* path,inventory& held,error& e){while(held.count<16){char name[24]{};snprintf(name,sizeof name,"held%u",unsigned(held.count));
  larch3::object_handle h{};if(!load(w,name,path,held,h,e))return false;}return w.object_count()==16;}
bool publish(larch3::workspace& w,larch3::merger_handle merger,inventory& held,larch3::object_handle& out,error& e){
  for(size_t i=0;i<held.count;++i)if(!w.drop_graph(held.h[i],e))return false;larch3::resident_merger_prepared_publish_report p{};
  if(!w.publish_merger_prepared("survivor",merger,out,p,e))return false;larch3::resident_merger_retire_report r{};return w.retire_merger(merger,r,e);}
void selected(const larch3::resident_merger_auto_best_report& r,const wb::prediction& p,uint64_t count){
  const auto k=p.negative<r.operation.max_moves?p.negative:r.operation.max_moves,batches=r.operation.novelty_coefficient?p.evaluated:0;CHECK(r.evaluation_complete&&r.common.completed&&
    r.evaluation_batches_attempted==batches&&r.evaluation_batches_verified==batches&&r.evaluation_batches_completed==batches&&r.native_cost_completed==(r.operation.novelty_coefficient?0:count*p.evaluated));
  for(uint64_t i=0;i<count;++i){CHECK(r.evaluated[i]==p.evaluated&&r.negative[i]==p.negative&&r.selected_count[i]==k&&
      r.common.phase.jobs[i].search.pairs==p.pairs&&r.common.phase.jobs[i].search.scored_pairs==p.valid&&
      r.common.phase.jobs[i].search.query_count==1+p.valid&&r.common.baseline[i].score==p.baseline&&r.common.baseline[i].ua_score==p.ua);
    for(uint64_t n=0;n<k;++n){const auto& a=r.selected[i][n];const auto& b=p.best[n];CHECK(a.move.candidate_index==b.index&&
      a.move.src==b.move.src&&a.move.dst==b.move.dst&&a.move.lca==b.move.lca&&a.move.score==b.move.score&&a.move.ua_score==b.move.ua&&
      a.parsimony_delta==b.delta&&a.cost==b.cost&&a.novel_partitions==(r.operation.novelty_coefficient?b.novelty:0));}}
}
void literals(){wb::prediction p{};REQUIRE(wb::predict(wb::six(),3,1,-2,1,false,true,p));
  CHECK(p.pairs==44&&p.valid==42&&p.evaluated==42&&p.negative==42&&p.baseline==2&&p.ua==1);
  const uint64_t index[]{11,12,13,17},src[]{4,4,4,5},dst[]{7,8,9,7};for(unsigned i=0;i<4;++i)CHECK(p.best[i].index==index[i]&&
    p.best[i].move.src==src[i]&&p.best[i].move.dst==dst[i]&&p.best[i].move.score==3&&p.best[i].novelty==4&&p.best[i].cost==-7);
  const uint64_t baseline[]{4,3,2},allowed[]{12,10,4},best[]{6,18,0};wr::membership empty{};
  for(unsigned g=0;g<3;++g){rf::named_tree t{};REQUIRE(rf::generation(g,t));const larch3::weighted_collect_options o{.query_bytes=0};
    REQUIRE(wr::predict(t.tree,uint64_t{2}<<g,empty,o,p));CHECK(p.baseline==baseline[g]&&p.valid==(g?24:12)&&p.evaluated==allowed[g]);
    if(g<2)CHECK(p.best[0].index==best[g]&&p.best[0].move.score==baseline[g+1]);}
}
void parallel(const larch3::resident_merger_auto_best_report& r,const larch3::workspace_options& o,uint64_t calls,uint64_t pairs,uint64_t scored,
              uint64_t row,uint64_t stage,uint64_t generation){
  const auto& p=r.parallel;const auto lanes=r.operation.scan_lanes;
  if(lanes==1){CHECK(!p.lanes&&!p.lane_reserved_bytes&&!p.attempted_scans&&!p.completed_scans&&!p.query_count&&!p.working.owners&&!p.scoring.owners&&
      !p.working.allocations&&!p.scoring.allocations&&!p.last.journal_complete&&!p.last_batch.started);return;}
  CHECK(p.lanes==lanes&&p.lane_reserved_bytes==lanes*(o.working_bytes+o.score_bytes)&&p.attempted_scans==calls&&p.completed_scans==calls&&
    p.initialized_lanes==calls*lanes&&p.submitted==calls*lanes&&p.succeeded==p.submitted&&!p.failed&&!p.cancelled&&
    p.pairs==pairs&&p.scored_pairs==scored&&p.query_count==calls+scored&&p.last_row==row&&p.last_stage==stage&&p.last_generation==generation&&
    p.last.journal_complete&&p.last.scan.complete&&p.last.scan.query_count==1+p.last.scan.scored_pairs&&p.last_batch.started&&p.last_batch.succeeded==lanes&&
    p.working.owners==lanes&&p.scoring.owners==lanes&&p.working.limit_bytes==lanes*o.working_bytes&&p.scoring.limit_bytes==lanes*o.score_bytes&&
    !p.working.current_bytes&&!p.scoring.current_bytes&&p.working.allocations&&p.scoring.allocations&&p.working.peak_upper_bound_bytes&&p.scoring.peak_upper_bound_bytes);
}
void whole(const char* path,storage_backend backing,uint32_t workers,uint64_t lanes,uint64_t count,larch3::weighted_collect_options policy){
  const auto base=wb::six();wb::prediction p{};REQUIRE(wb::predict(base,3,policy.parsimony_coefficient,policy.novelty_coefficient,policy.delta_ceiling,policy.all_scored,true,p));
  const auto k=p.negative<policy.max_moves?p.negative:policy.max_moves;cp::union_model expected{};REQUIRE(expected.add(base,true));
  for(uint64_t i=0;i<count;++i)REQUIRE(expected.add(base,true));for(uint64_t n=0;n<k;++n)for(uint64_t i=0;i<count;++i){auto t=base;t.apply(p.best[n].move.src,p.best[n].move.dst);REQUIRE(expected.add(t,true));}
  memory_budget main{64*mib};error e{};auto o=larch3_test::options(backing,workers);o.aggregate_bytes=2048*mib;policy.scan_lanes=lanes;
  {larch3::workspace w{main,o};inventory held{};larch3::object_handle input{},tree{};REQUIRE(load(w,"base",path,held,input,e));
    larch3::merger_handle merger{};larch3::resident_merger_begin_report begin{};REQUIRE(w.begin_merger("builder",input,merger,begin,e)&&assigned(w,path,held,tree,e));
    const auto* source=w.graph_view(tree,e);const auto* raw=w.graph_view(input,e);REQUIRE(source&&raw);CHECK(wt::exact_output(*raw,base,*source));
    fitch_test::frozen frozen{*source};REQUIRE(fill(w,path,held,e));const auto reserved=w.reserved_bytes();const larch3::object_handle inputs[]{tree,tree};
    const larch3::automatic_clade_options selection{.switch_after=1,.min_leaves=2,.max_leaves=8,.selection_seed=1979,.radius=3,.pair_cap=44};
    larch3::resident_merger_auto_best_report r{};REQUIRE(w.collect_merger_auto_best(merger,inputs,size_t(count),12,selection,policy,r,e));selected(r,p,count);
    parallel(r,o,count,count*p.pairs,count*p.valid,count-1,0,0);const auto& c=r.common;const auto group=lanes>1?lanes*(o.working_bytes+o.score_bytes):0;
    CHECK(c.reserved_bytes==reserved+o.controller_bytes+count*(o.working_bytes+2*o.output_bytes+(policy.novelty_coefficient?policy.query_bytes:0))+group&&
      c.baseline_added==count&&c.alternatives_added==count*k&&c.merge.graphs_added==expected.inputs&&c.merge.source_nodes==expected.source_nodes&&
      c.merge.source_edges==expected.source_edges&&c.status.nodes==expected.nodes&&c.status.edges==expected.edges&&
      c.merge.duplicate_nodes==expected.source_nodes-expected.inputs-(expected.nodes-1)&&c.merge.duplicate_edges==expected.source_edges-expected.edges&&
      r.queries==(policy.novelty_coefficient?count*p.evaluated:0)&&w.object_count()==16&&frozen.unchanged(*source));
    const uint64_t trials=(lanes==1?p.valid:0)+(policy.novelty_coefficient?p.evaluated:0)+k;wt::pair pairs[wt::pair_capacity]{};size_t size{};REQUIRE(base.enumerate(3,pairs,size));uint64_t edges=9;
    const auto add=[&](const wt::pair& pair){edges+=base.nodes[base.nodes[pair.src].parent].degree==2?4:3;};
    for(uint64_t n=0;n<size;++n)if(pairs[n].valid){if(lanes==1)add(pairs[n]);if(policy.novelty_coefficient&&(policy.all_scored||int64_t(pairs[n].score)-int64_t(p.baseline)<=policy.delta_ceiling))add(pairs[n]);}
    for(uint64_t n=0;n<k;++n)add(p.best[n].move);
    for(uint64_t i=0;i<count;++i){const auto& job=c.phase.jobs[i];CHECK(job.search.ranked_moves==0&&job.search.ties==18&&job.search.worse==24&&
      job.working.trial_started==trials&&job.working.trial_rolled_back==trials&&!job.working.trial_committed&&job.working.node_slots==10+trials&&job.working.edge_slots==edges&&
      !c.working[i].current_bytes&&!c.assigned[i].current_bytes&&!r.query[i].current_bytes&&!c.rows[i].selection.rng_draws);}
    larch3::object_handle out{};REQUIRE(publish(w,merger,held,out,e));CHECK(expected.matches(*w.graph_view(out,e)));w.clear();
  }CHECK(!main.current());
}
void proper(const char* const* paths,storage_backend backing,uint32_t workers,uint64_t lanes){
  wb::prediction p{};REQUIRE(wb::predict(wb::proper(),3,1,-1,0,false,false,p));CHECK(p.pairs==8&&p.valid==4&&p.evaluated==4&&p.best[0].index==2);
  memory_budget main{64*mib},scratch{16*mib};error e{};auto o=larch3_test::options(backing,workers);o.aggregate_bytes=2048*mib;
  {larch3::workspace w{main,o};inventory held{};larch3::object_handle c{},g{},tree{};REQUIRE(load(w,"baseC",paths[2],held,c,e)&&load(w,"baseG",paths[3],held,g,e));
    larch3::merger_handle merger{};larch3::resident_merger_begin_report begin{};larch3::resident_merger_add_report add{};
    REQUIRE(w.begin_merger("builder",c,merger,begin,e)&&w.add_merger(merger,g,add,e)&&assigned(w,paths[4],held,tree,e)&&fill(w,paths[2],held,e));
    const auto* source=w.graph_view(tree,e);REQUIRE(source);fitch_test::frozen frozen{*source};
    const larch3::automatic_clade_options selection{.iteration=1,.switch_after=1,.min_leaves=3,.max_leaves=3,.selection_seed=1979,.radius=3,.pair_cap=16};
    larch3::weighted_collect_options policy{.parsimony_coefficient=1,.novelty_coefficient=-1,.max_moves=1,.query_bytes=16*mib};policy.scan_lanes=lanes;
    larch3::resident_merger_auto_best_report r{};REQUIRE(w.collect_merger_auto_best(merger,&tree,1,12,selection,policy,r,e));selected(r,p,1);parallel(r,o,1,8,4,0,0,0);const auto& x=r.common;
    CHECK(x.rows[0].proper&&x.rows[0].boundary_entries==1&&x.rows[0].selection.selected_node==2&&!x.rows[0].selection.rng_draws&&
      x.fragment_baselines_added==1&&x.fragment_alternatives_added==1&&x.merge.graphs_added==2&&x.merge.source_nodes==16&&x.merge.source_edges==14&&
      x.merge.fragment_context_attachments==4&&x.status.nodes==13&&x.status.edges==22&&x.phase.jobs[0].working.trial_started==(lanes==1?9u:5u)&&
      x.phase.jobs[0].working.trial_rolled_back==(lanes==1?9u:5u)&&!x.phase.jobs[0].working.trial_committed&&frozen.unchanged(*source)&&w.object_count()==16);
    larch3::object_handle out{};REQUIRE(publish(w,merger,held,out,e));CHECK(wr::science(*w.graph_view(out,e),wb::proper_expected(),scratch,e));w.clear();
  }CHECK(!main.current()&&!scratch.current());
}
void radii(const char* const* paths,storage_backend backing,uint32_t workers,uint64_t lanes){
  memory_budget main{64*mib};error e{};auto o=larch3_test::options(backing,workers);o.aggregate_bytes=2048*mib;
  {larch3::workspace w{main,o};inventory held{};larch3::object_handle base{},tree{};REQUIRE(load(w,"base",paths[1],held,base,e));
    larch3::merger_handle merger{};larch3::resident_merger_begin_report begin{};REQUIRE(w.begin_merger("builder",base,merger,begin,e)&&assigned(w,paths[5],held,tree,e)&&fill(w,paths[1],held,e));
    const auto* source=w.graph_view(tree,e);const auto* raw=w.graph_view(held.h[1],e);REQUIRE(source&&raw);CHECK(wt::exact_output(*raw,wr::fixed(),*source));fitch_test::frozen frozen{*source};
    const auto reserved=w.reserved_bytes();const larch3::automatic_clade_options selection{.switch_after=1,.min_leaves=2,.max_leaves=8,.selection_seed=1979,.radius=2,.pair_cap=64};
    larch3::weighted_radius_options operation{.scoring={.query_bytes=0},.max_stages=3,.refresh_whole=true,.refresh_seed=1979,.refresh_source_bytes=32*mib};operation.scoring.scan_lanes=lanes;
    larch3::resident_merger_auto_radii_report r{};REQUIRE(w.collect_merger_auto_radii(merger,&tree,1,12,selection,operation,r,e));const auto& c=r.last.common;
    CHECK(r.completed&&r.completed_stages==3&&r.radius_bound_reached&&!r.stage_limit_reached&&r.refresh_attempts==2&&r.refresh_completed==2&&
      r.source_generation[0]==2&&r.working_initializations[0]==3&&r.temporary_initializations[0]==2&&r.working_ready[0]&&r.private_whole_source[0]&&
      r.depth[0]==4&&r.radius_bound[0]==8&&r.baseline_added==3&&r.alternatives_added==2&&r.public_add_attempts==5&&
      c.reserved_bytes==reserved+o.controller_bytes+o.working_bytes+2*o.output_bytes+32*mib+(lanes>1?lanes*(o.working_bytes+o.score_bytes):0)&&
      c.merge.graphs_added==6&&c.merge.source_nodes==61&&c.merge.source_edges==57&&c.merge.duplicate_nodes==37&&c.merge.duplicate_edges==26&&c.status.nodes==19&&c.status.edges==31);
    const uint64_t evaluated[]{12,10,4},initial[]{10,10,10};for(uint64_t s=0;s<3;++s)CHECK(r.stages[s].radius==(uint64_t{2}<<s)&&r.stages[s].source_generation[0]==s&&
      r.stages[s].initial_node_slots[0]==initial[s]&&r.stages[s].scored_pairs==(s?24:12)&&r.stages[s].evaluated==evaluated[s]&&r.stages[s].selected==(s==2?0u:1u));
    const auto& refresh=r.last_refresh;CHECK(refresh.complete&&refresh.generation==2&&refresh.preparation.minimum_mutations==2&&refresh.rows[0].id==14&&
      refresh.rows[0].score==2&&!refresh.rows[0].ua_score&&refresh.rows[0].sampling.selected_mutations==2&&!refresh.rows[0].sampling.rng_draws&&
      r.retired_work[0].generations==2&&r.retired_work[0].node_slots==(lanes==1?58u:22u)&&r.retired_work[0].edge_slots==(lanes==1?170u:26u)&&
      r.retired_work[0].trial_started==(lanes==1?38u:2u)&&c.phase.jobs[0].working.node_slots==(lanes==1?34u:10u)&&
      c.phase.jobs[0].working.edge_slots==(lanes==1?105u:9u)&&c.phase.jobs[0].working.trial_started==(lanes==1?24u:0u)&&
      !c.phase.jobs[0].working.trial_committed&&frozen.unchanged(*source)&&w.object_count()==16);
    parallel(r.last,o,3,84,60,0,2,2);larch3::object_handle out{};REQUIRE(publish(w,merger,held,out,e));CHECK(ac::science(*w.graph_view(out,e),rf::complete()));w.clear();
  }CHECK(!main.current());
}
bool raw_unchanged(const fitch_test::frozen& saved,const graph& g){bool same=saved.count==fitch_test::frozen::size(g);if(same)saved.transfer(g,nullptr,same);
  return same&&saved.live==g.memory->current()&&!memcmp(&saved.metrics,&g.metrics,sizeof(saved.metrics))&&!memcmp(&saved.genomes,&g.genome_storage.metrics(),sizeof(saved.genomes));}
void rounds(const char* path,storage_backend backing,uint32_t workers,uint64_t lanes,uint64_t count){
  memory_budget main{64*mib},scratch{16*mib};error e{};auto o=larch3_test::options(backing,workers);o.aggregate_bytes=2048*mib;
  {larch3::workspace w{main,o};inventory held{};larch3::object_handle base{};REQUIRE(load(w,"base",path,held,base,e));
    larch3::merger_handle merger{};larch3::resident_merger_begin_report begin{};REQUIRE(w.begin_merger("builder",base,merger,begin,e)&&fill(w,path,held,e));
    const auto* source=w.graph_view(base,e);REQUIRE(source&&source->memory==&main);fitch_test::frozen frozen{*source};const auto reserved=w.reserved_bytes(),current=main.current();
    larch3::automatic_round_options operation{};operation.sample_seed=1979;operation.max_iterations=4;operation.patience=1;operation.source_bytes=32*mib;operation.initial_tree_bytes=32*mib;
    operation.selection={.iteration=7,.switch_after=__UINT64_MAX__,.min_leaves=2,.max_leaves=8,.selection_seed=1979,.radius=2,.pair_cap=64};
    operation.radii.scoring.query_bytes=0;operation.radii.scoring.scan_lanes=lanes;operation.radii.max_stages=2;operation.radii.refresh_whole=true;
    operation.radii.refresh_seed=1979;operation.radii.refresh_source_bytes=32*mib;larch3::resident_merger_auto_rounds_report r{};
    REQUIRE(w.collect_merger_auto_rounds(merger,12,size_t(count),operation,r,e));const auto& last=r.last;const auto& c=last.last.common;
    CHECK(r.completed&&r.completed_iterations==3&&r.attempted_iterations==3&&r.patience_triggered&&!r.iteration_limit_reached&&r.objective_observed&&
      r.observed_pre_iteration_objective==2&&r.best_observed_objective==2&&r.idle_iterations==1&&r.baseline_added==6*count&&r.alternatives_added==2*count&&
      r.public_add_attempts==8*count&&r.completed_stages==6&&r.refresh_completed==3&&r.merge.graphs_added==1+8*count&&
      r.merge.source_nodes==11+80*count&&r.merge.source_edges==12+72*count&&r.status.nodes==19&&r.status.edges==31);
    uint64_t allocations{},copies{},peak{};for(uint64_t k=0;k<3;++k){const auto& t=r.iterations[k];CHECK(t.completed&&t.prepared&&t.collector_entered&&t.start==12+k*2*count&&
      t.selection_iteration==7+k&&t.observed_pre_iteration_objective==(k?2u:5u)&&t.best_observed_objective==(k?2u:5u)&&t.idle_iterations==(k?k-1:0)&&
      t.baseline_added==2*count&&t.alternatives_added==(k?0u:2*count)&&t.completed_stages==2&&t.refresh_completed==1);
      for(uint64_t i=0;i<count;++i)CHECK(t.initial_sampled_mutations[i]==(k?2u:5u)&&t.initial_score[i]==(k?2u:4u)&&!t.initial_ua_score[i]);
      allocations+=t.temporary_allocations;copies+=t.temporary_tracked_copy_bytes;if(t.reserved_bytes>peak)peak=t.reserved_bytes;}
    const auto expected=reserved+o.controller_bytes+64*mib+count*(32*mib+o.working_bytes+2*o.output_bytes)+(lanes>1?lanes*(o.working_bytes+o.score_bytes):0);
    uint64_t last_allocations{},last_copies{};const auto account=[&](const larch3::resident_spr_budget& b){last_allocations+=b.allocations;last_copies+=b.tracked_copy_bytes;};
    account(r.initial_source);account(c.controller);account(last.refresh_source);for(uint64_t i=0;i<count;++i){account(r.initial_trees[i]);account(c.extracted[i]);account(c.working[i]);account(c.assigned[i]);account(last.last.query[i]);}
    last_allocations+=last.last.parallel.working.allocations+last.last.parallel.scoring.allocations;
    last_copies+=last.last.parallel.working.tracked_copy_bytes+last.last.parallel.scoring.tracked_copy_bytes;
    CHECK(r.reserved_bytes==expected&&peak==expected&&r.temporary_allocations==allocations&&r.temporary_tracked_copy_bytes==copies&&
      r.iterations[2].temporary_allocations==last_allocations&&r.iterations[2].temporary_tracked_copy_bytes==last_copies&&
      r.initial.preparation.minimum_mutations==2&&r.initial.rows[0].id==12+4*count&&!r.initial.rows[0].sampling.rng_draws&&
      last.last_refresh.attempted&&last.last_refresh.complete&&last.last_refresh.preparation.minimum_mutations==2&&
      last.last_refresh.generation==1&&last.last_refresh.rows[0].id==12+5*count&&last.last_refresh.rows[0].score==2&&
      last.refresh_source.allocations&&last.completed_stages==2&&last.source_generation[0]==1&&
      !r.initial_source.current_bytes&&!c.controller.current_bytes&&raw_unchanged(frozen,*source)&&main.current()==current&&
      main.allocation_count()>frozen.allocations&&main.tracked_copy_bytes()>=frozen.copies&&w.object_count()==16);
    for(uint64_t i=0;i<count;++i)CHECK(c.phase.jobs[i].working.node_slots==(lanes==1?34u:10u)&&c.phase.jobs[i].working.edge_slots==(lanes==1?105u:9u)&&
      c.phase.jobs[i].working.trial_started==(lanes==1?24u:0u)&&c.phase.jobs[i].working.trial_rolled_back==(lanes==1?24u:0u)&&!c.phase.jobs[i].working.trial_committed&&
      !c.rows[i].tree.owner&&!c.sources[i].owner&&!r.initial_trees[i].current_bytes&&!c.working[i].current_bytes&&!c.assigned[i].current_bytes&&!c.extracted[i].current_bytes);
    parallel(last.last,o,2*count,52*count,36*count,count-1,1,1);
    larch3::object_handle out{};REQUIRE(publish(w,merger,held,out,e));const auto* result=w.graph_view(out,e);REQUIRE(result);
    CHECK(ac::science(*result,rf::complete())&&validate_semantics(*result,{.memory=&scratch},e)&&validate_semantics_dense(*result,{.memory=&scratch},e));w.clear();
  }CHECK(!main.current()&&!scratch.current());
}
void number(const char* key,uint64_t value){printf(" %s=%llu",key,static_cast<unsigned long long>(value));}
template<class B>void budget(const char* name,const B& b){printf("budget %s",name);number("limit",b.limit_bytes);number("current",b.current_bytes);number("peak",b.peak_bytes);
  number("scratch_peak",b.scratch_peak_bytes);number("allocations",b.allocations);number("copies",b.tracked_copy_bytes);putchar('\n');}
void lane_budget(const char* name,const larch3::resident_parallel_budget_totals& b){printf("lane_budget %s",name);number("owners",b.owners);number("limit",b.limit_bytes);number("current",b.current_bytes);
  number("peak_upper_bound",b.peak_upper_bound_bytes);number("scratch_peak_upper_bound",b.scratch_peak_upper_bound_bytes);number("allocations",b.allocations);number("copies",b.tracked_copy_bytes);putchar('\n');}
int benchmark(int argc,char** argv){if(argc!=5||strcmp(argv[1],"--bench")||(strcmp(argv[3],"1")&&strcmp(argv[3],"4")))return 2;
  const unsigned lanes=!strcmp(argv[3],"4")?4:1;const auto started=clock_ns();memory_budget main{256*mib},scratch{128*mib},writer{64*mib};error e{};
  auto o=larch3_test::options(storage_backend::chain,lanes);o.max_nodes=20000;o.max_edges=40000;o.max_search_nodes=20000;o.max_search_leaves=10000;o.tile_sites=16;
  o.max_active_sites=1000000;o.max_node_site_work=1000000000;o.controller_bytes=128*mib;o.working_bytes=64*mib;o.score_bytes=64*mib;o.output_bytes=128*mib;o.merge_bytes=256*mib;o.aggregate_bytes=4096*mib;
  larch3::workspace w{main,o};larch3::object_handle raw{};larch3::merger_handle merger{};larch3::resident_merger_begin_report began{};
  if(!w.load("source",argv[2],raw,e))return 1;const auto* input=w.graph_view(raw,e);
  if(!input||input->nodes.size()!=13299||input->edges.size()!=13298||input->reference_sequence.size!=29903)return 1;
  if(!w.begin_merger("builder",raw,merger,began,e)||!w.drop_graph(raw,e))return 1;const auto preparation_ns=clock_ns()-started;
  larch3::automatic_round_options operation{};operation.sample_seed=1979;operation.max_iterations=1;operation.patience=1;operation.source_bytes=128*mib;operation.initial_tree_bytes=128*mib;
  operation.selection={.switch_after=0,.min_leaves=32,.max_leaves=64,.selection_seed=1979,.radius=2,.pair_cap=8192};operation.radii.max_stages=1;
  operation.radii.scoring.delta_ceiling=-1;operation.radii.scoring.query_bytes=0;operation.radii.scoring.scan_lanes=lanes;larch3::resident_merger_auto_rounds_report r{};
  const auto at=clock_ns();const bool completed=w.collect_merger_auto_rounds(merger,12,1,operation,r,e);const auto api_ns=clock_ns()-at;const auto& c=r.last.last.common;const auto& p=r.last.last.parallel;
  printf("weighted_parallel_bench");number("lanes",lanes);number("completed",completed);number("problem",unsigned(e.code));number("problem_offset",e.offset);number("preparation_ns",preparation_ns);number("api_wall_ns",api_ns);
  number("pre_objective",r.observed_pre_iteration_objective);number("initial_sampled",r.initial.rows[0].sampling.selected_mutations);number("initial_fitch",r.initial.rows[0].score);
  number("selected_node",c.rows[0].selection.selected_node);number("selected_leaves",c.rows[0].selection.selected_leaves);number("boundary_entries",c.rows[0].boundary_entries);
  number("pairs",c.phase.jobs[0].search.pairs);number("scored",c.phase.jobs[0].search.scored_pairs);number("queries",c.phase.jobs[0].search.query_count);number("profitable",c.phase.jobs[0].search.profitable_pairs);
  number("ties",c.phase.jobs[0].search.ties);number("worse",c.phase.jobs[0].search.worse);number("scan_report_ns",lanes>1?p.score_ns:c.phase.jobs[0].search.scan_ns);number("scan_query_work_ns",lanes>1?p.last.scan.query_ns:c.phase.jobs[0].search.query_ns);
  number("scan_total_ns",lanes>1?p.total_ns:c.phase.jobs[0].search.total_ns);number("lane_enumeration_ns",p.enumeration_ns);
  number("lane_initialize_ns",p.initialize_ns);number("lane_reserved",p.lane_reserved_bytes);number("reserved",r.reserved_bytes);number("public_add_attempts",r.public_add_attempts);number("baselines",r.baseline_added);number("alternatives",r.alternatives_added);
  number("graphs_added",r.merge.graphs_added);number("source_nodes",r.merge.source_nodes);number("source_edges",r.merge.source_edges);number("nodes",r.status.nodes);number("edges",r.status.edges);putchar('\n');
  budget("initial_source",r.initial_source);budget("initial_tree",r.initial_trees[0]);budget("controller",c.controller);budget("extracted",c.extracted[0]);budget("main_work",c.working[0]);budget("assigned",c.assigned[0]);
  lane_budget("work",p.working);lane_budget("score",p.scoring);
  if(!completed){fprintf(stderr,"weighted consumer benchmark: %s\n",e.message);return 1;}
  for(uint64_t i=0;i<r.last.last.selected_count[0];++i){const auto& x=r.last.last.selected[0][i];printf("selected");number("index",i);number("candidate",x.move.candidate_index);number("src",x.move.src);number("dst",x.move.dst);
    number("lca",x.move.lca);number("score",x.move.score);number("ua",x.move.ua_score);printf(" delta=%lld cost=%lld\n",static_cast<long long>(x.parsimony_delta),static_cast<long long>(x.cost));}
  larch3::object_handle out{};larch3::resident_merger_prepared_publish_report publication{};larch3::resident_merger_retire_report retired{};const auto publication_at=clock_ns();
  if(!w.publish_merger_prepared("owned",merger,out,publication,e)||!w.retire_merger(merger,retired,e)){
    fprintf(stderr,"weighted benchmark publication: %s code%u offset%llu\n",e.message,unsigned(e.code),static_cast<unsigned long long>(e.offset));return 1;}
  const auto publication_ns=clock_ns()-publication_at;budget("retired_merger",retired.released);budget("owned_output",publication.common.output);const auto* result=w.graph_view(out,e);
  if(!result||!validate_semantics(*result,{.memory=&scratch},e)||!validate_semantics_dense(*result,{.memory=&scratch},e)||!save_native(*result,argv[4],writer,e))return 1;
  printf("owned_output");number("nodes",result->nodes.size());number("edges",result->edges.size());number("mutations",result->mutations.size());number("alleles",result->alleles.size());number("publication_ns",publication_ns);
  number("before_cleanup_ns",clock_ns()-started);number("main_current",main.current());number("main_peak",main.peak());number("main_allocations",main.allocation_count());number("main_copies",main.tracked_copy_bytes());putchar('\n');w.clear();return main.current()?1:0;
}
} // namespace
int main(int argc,char** argv){if(argc>1)return benchmark(argc,argv);literals();char directory[]="/tmp/ogi-weighted-parallel-XXXXXX";if(!mkdtemp(directory))return 1;char paths[6][512]{};const char* names[6]{};
  for(unsigned i=0;i<6;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);names[i]=paths[i];memory_budget source_memory{32*mib},writer{8*mib};graph g{};error e{};
    const load_options options{.memory=&source_memory};const bool made=i==0?budgeted_command_test::source(g,options,e):i==1?ac::ct::emit(g,options,e):
      i==5?ac::ct::selected_tree(g,options,e):fc::emit(i==2?wb::proper_base(1):i==3?wb::proper_base(2):wb::proper_source(),g,options,e);
    if(!made||!save_native(g,paths[i],writer,e)){fprintf(stderr,"parallel weighted fixture: %s\n",e.message);return 1;}}
  larch3::weighted_collect_options policy{.parsimony_coefficient=1,.novelty_coefficient=-2,.delta_ceiling=1,.max_moves=4,.query_bytes=16*mib};
  whole(names[0],storage_backend::chain,1,1,2,policy);whole(names[0],storage_backend::chain,4,4,2,policy);whole(names[0],storage_backend::cdra,1,4,2,policy);
  policy.parsimony_coefficient=0;policy.novelty_coefficient=-1;policy.delta_ceiling=0;whole(names[0],storage_backend::chain,4,4,1,policy);
  policy.parsimony_coefficient=-1;policy.novelty_coefficient=0;policy.delta_ceiling=1;policy.max_moves=1;policy.query_bytes=0;whole(names[0],storage_backend::chain,4,4,1,policy);
  proper(names,storage_backend::chain,1,1);proper(names,storage_backend::cdra,4,4);
  radii(names,storage_backend::chain,1,1);radii(names,storage_backend::cdra,4,4);
  rounds(names[1],storage_backend::chain,1,1,2);rounds(names[1],storage_backend::cdra,4,4,2);
  for(auto path:names)CHECK(!unlink(path));CHECK(!rmdir(directory));
  if(!failures)puts("independent full signed journals, MAIN/lane histories, fixed boundary and refreshed optimizer science pass");return failures?1:0;
}
