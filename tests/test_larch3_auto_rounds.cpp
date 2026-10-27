#include "weighted_refresh_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace ac=all_collect_test;namespace rf=weighted_refresh_test;namespace wr=weighted_radii_test;
namespace {
int failures{};void check(bool good,int line){if(!good){fprintf(stderr,"automatic rounds science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
constexpr uint64_t mib=uint64_t{1}<<20;
uint64_t minimum(const ac::projection& p){uint64_t scores[16]{},count{},best=__UINT64_MAX__;
  if(!ac::world_scores(p,0,scores,count))return best;for(uint64_t i=0;i<count;++i)if(scores[i]<best)best=scores[i];return best;}
void literals(){ac::projection initial{};for(auto e:ac::base)initial.add(e);initial.finish();
  CHECK(minimum(initial)==5&&minimum(rf::complete())==2);const auto tree=wr::fixed();int32_t assigned[radius_walk_test::capacity][3]{};uint64_t score{},ua{};
  CHECK(tree.score(score,ua,assigned)&&score==4&&!ua);rf::named_tree optimal{};REQUIRE(rf::generation(2,optimal));
  const larch3::weighted_collect_options policy{.query_bytes=0};wr::membership empty{};weighted_best_test::prediction two{},four{};
  REQUIRE(wr::predict(optimal.tree,2,empty,policy,two)&&wr::predict(optimal.tree,4,empty,policy,four));
  CHECK(two.valid==12&&two.evaluated==4&&!two.negative&&four.valid==24&&four.evaluated==4&&!four.negative);}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& merger,larch3::object_handle (&held)[16],error& e){
  larch3::object_handle input{};larch3::resident_merger_begin_report began{};
  if(!w.load("source",path,input,e)||!w.begin_merger("builder",input,merger,began,e)||!w.drop_graph(input,e))return false;
  for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);if(!w.load(name,path,held[i],e))return false;}return w.object_count()==16;
}
// Loaded graphs share MAIN with temporary descriptor allocations. Their
// payload/metrics/live ownership stay fixed; the global history cannot freeze.
bool unchanged_raw_payload(const fitch_test::frozen& saved,const graph& g){bool same=saved.count==fitch_test::frozen::size(g);
  if(same)saved.transfer(g,nullptr,same);return same&&saved.live==g.memory->current()&&
    !memcmp(&saved.metrics,&g.metrics,sizeof(saved.metrics))&&!memcmp(&saved.genomes,&g.genome_storage.metrics(),sizeof(saved.genomes));}
struct totals{uint64_t allocations{},copies{};};
totals retired_work(const larch3::resident_merger_auto_rounds_report& r){totals out{};const auto& c=r.last.last.common;
  const auto add=[&](const larch3::resident_spr_budget& b){out.allocations+=b.allocations;out.copies+=b.tracked_copy_bytes;};
  add(r.initial_source);add(c.controller);add(r.last.refresh_source);
  for(uint64_t i=0;i<r.count;++i){add(r.initial_trees[i]);add(c.extracted[i]);add(c.working[i]);add(c.assigned[i]);add(r.last.last.query[i]);}return out;}
void observations(const larch3::resident_merger_auto_rounds_report& r,uint64_t count,uint64_t maximum){
  const uint64_t iterations=maximum==1?1:3,attempts=2*count*(iterations+1),inputs=1+attempts;
  CHECK(r.attempted&&r.completed&&!r.cancelled&&r.problem==errc::none&&r.start==12&&r.count==count&&r.caller_report_bytes==sizeof(r)&&
    r.attempted_iterations==iterations&&r.completed_iterations==iterations&&r.objective_observed&&
    r.observed_pre_iteration_objective==(iterations==1?5u:2u)&&r.best_observed_objective==(iterations==1?5u:2u)&&
    r.idle_iterations==(iterations==1?0u:1u)&&r.patience_triggered==(iterations==3)&&r.iteration_limit_reached==(iterations==1)&&
    r.public_add_attempts==attempts&&r.baseline_added==2*count*iterations&&r.alternatives_added==2*count&&
    r.completed_stages==2*iterations&&r.refresh_completed==iterations&&r.status.nodes==19&&r.status.edges==31);
  uint64_t allocations{},copies{},elapsed{},maximum_reservation{};
  for(uint64_t k=0;k<iterations;++k){const auto& t=r.iterations[k];const uint64_t objective=k?2:5;
    CHECK(t.iteration==k&&t.start==12+k*2*count&&t.selection_iteration==7+k&&t.attempted&&t.prepared&&t.collector_entered&&t.completed&&
      !t.cancelled&&t.objective_observed&&t.observed_pre_iteration_objective==objective&&t.best_observed_objective==objective&&
      t.idle_iterations==(k?k-1:0)&&t.public_add_attempts==(k?2:4)*count&&t.baseline_added==2*count&&t.alternatives_added==(k?0:2*count)&&
      t.completed_stages==2&&t.refresh_completed==1);
    for(uint64_t i=0;i<count;++i)CHECK(t.initial_score[i]==(k?2u:4u)&&!t.initial_ua_score[i]);
    allocations+=t.temporary_allocations;copies+=t.temporary_tracked_copy_bytes;elapsed+=t.total_ns;
    if(t.reserved_bytes>maximum_reservation)maximum_reservation=t.reserved_bytes;
  }
  CHECK(r.temporary_allocations==allocations&&r.temporary_tracked_copy_bytes==copies&&r.iterations_ns==elapsed&&r.total_ns>=elapsed&&r.reserved_bytes==maximum_reservation&&
    r.merge.graphs_added==inputs&&r.merge.source_nodes==11+10*attempts&&r.merge.source_edges==12+9*attempts&&
    r.merge.duplicate_nodes==r.merge.source_nodes-inputs-18&&r.merge.duplicate_edges==r.merge.source_edges-31);
  for(uint64_t k=iterations;k<4;++k)CHECK(!r.iterations[k].attempted&&!r.iterations[k].objective_observed&&!r.iterations[k].public_add_attempts);
}
void science(const char* path,storage_backend backing,uint32_t workers,uint64_t count,uint64_t maximum){
  memory_budget main{64*mib},scratch{16*mib};error e{};auto o=larch3_test::options(backing,workers);o.aggregate_bytes=2048*mib;
  {larch3::workspace w{main,o};larch3::merger_handle merger{};larch3::object_handle held[16]{};REQUIRE(open(w,path,merger,held,e));
    const auto* original=w.graph_view(held[0],e);REQUIRE(original);fitch_test::frozen frozen{*original};const auto reserved=w.reserved_bytes(),current=main.current();
    larch3::automatic_round_options operation{};operation.selection={.iteration=7,.switch_after=100,.min_leaves=2,.max_leaves=8,.selection_seed=1979,.radius=2,.pair_cap=64};
    operation.radii.scoring.query_bytes=0;operation.radii.max_stages=2;operation.radii.refresh_whole=true;operation.radii.refresh_seed=1979;operation.radii.refresh_source_bytes=32*mib;
    operation.sample_seed=1979;operation.max_iterations=maximum;operation.patience=1;operation.source_bytes=32*mib;operation.initial_tree_bytes=32*mib;
    larch3::resident_merger_auto_rounds_report r{};REQUIRE(w.collect_merger_auto_rounds(merger,12,size_t(count),operation,r,e));observations(r,count,maximum);
    const uint64_t iterations=maximum==1?1:3,start=12+(iterations-1)*2*count;const auto& initial=r.initial;const auto& last=r.last;const auto& c=last.last.common;
    const auto work=retired_work(r);const uint64_t reservation=reserved+o.controller_bytes+operation.source_bytes+operation.radii.refresh_source_bytes+
      count*(operation.initial_tree_bytes+o.working_bytes+2*o.output_bytes);
    CHECK(r.reserved_bytes==reservation&&c.reserved_bytes==reservation&&r.iterations[iterations-1].temporary_allocations==work.allocations&&
      r.iterations[iterations-1].temporary_tracked_copy_bytes==work.copies);
    CHECK(w.object_count()==16&&w.reserved_bytes()==reserved&&main.current()==current&&original->memory==&main&&unchanged_raw_payload(frozen,*original)&&
      main.allocation_count()>frozen.allocations&&main.tracked_copy_bytes()>=frozen.copies&&initial.attempted&&initial.complete&&
      initial.snapshot.complete&&initial.snapshot.validated&&initial.preparation.prepared&&initial.preparation.minimum_mutations==(iterations==1?5u:2u)&&
      initial.sampling.succeeded==count&&initial.assignment.succeeded==count&&last.completed&&last.completed_stages==2&&last.stage_limit_reached&&
      last.refresh_completed==1&&c.count==count&&c.start==start&&c.merge.graphs_added==r.merge.graphs_added&&
      !r.initial_source.current_bytes&&r.initial_source.limit_bytes==operation.source_bytes&&r.initial_source.allocations&&!c.controller.current_bytes);
    for(uint64_t i=0;i<count;++i){const auto& row=initial.rows[i];CHECK(row.id==start+i&&row.assigned&&row.score==(iterations==1?4u:2u)&&!row.ua_score&&
      row.sampling.selected_nodes==10&&row.sampling.selected_edges==9&&row.sampling.selected_mutations==(iterations==1?5u:2u)&&!row.sampling.rng_draws&&
      row.nodes==10&&row.edges==9&&row.mutations==(iterations==1?4u:2u)&&c.phase.jobs[i].id==start+i&&c.rows[i].whole&&c.rows[i].before_switch&&
      !c.rows[i].selection.attempted&&!c.rows[i].selection.rng_draws&&!c.rows[i].tree.owner&&!c.sources[i].owner&&
      !r.initial_trees[i].current_bytes&&r.initial_trees[i].limit_bytes==operation.initial_tree_bytes&&r.initial_trees[i].allocations&&
      !c.working[i].current_bytes&&!c.assigned[i].current_bytes&&!c.extracted[i].current_bytes&&!last.last.query[i].current_bytes);}
    if(iterations==1)CHECK(r.observed_pre_iteration_objective==5&&initial.rows[0].score==4&&last.last_refresh.preparation.minimum_mutations==3&&
      last.last_refresh.rows[0].score==3&&c.phase.jobs[0].search.baseline_score==3&&minimum(rf::complete())==2);
    else CHECK(last.last_refresh.attempted&&last.last_refresh.complete&&last.last_refresh.snapshot.complete&&last.last_refresh.preparation.prepared&&
      last.last_refresh.preparation.minimum_mutations==2&&last.last_refresh.generation==1&&last.source_generation[0]==1&&
      last.last_refresh.rows[0].id==start+count&&last.last_refresh.rows[0].sampling.selected_mutations==2&&last.last_refresh.rows[0].score==2&&
      last.refresh_source.allocations&&c.phase.jobs[0].search.baseline_score==2&&c.phase.jobs[0].working.node_slots==34&&c.phase.jobs[0].working.edge_slots==105);
    for(auto h:held)REQUIRE(w.drop_graph(h,e));larch3::object_handle output{};larch3::resident_merger_prepared_publish_report publication{};
    larch3::resident_merger_retire_report retired{};REQUIRE(w.publish_merger_prepared("owned",merger,output,publication,e)&&w.retire_merger(merger,retired,e));
    const auto* graph=w.graph_view(output,e);REQUIRE(graph);CHECK(validate_semantics(*graph,{.memory=&scratch},e)&&
      validate_semantics_dense(*graph,{.memory=&scratch},e)&&ac::science(*graph,rf::complete()));w.clear();
  }CHECK(!main.current()&&!scratch.current());
}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-auto-rounds-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};
  snprintf(path,sizeof path,"%s/source.pb",directory);{memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    if(!ac::ct::emit(g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}
  science(path,storage_backend::chain,1,1,4);science(path,storage_backend::chain,1,2,4);science(path,storage_backend::cdra,4,2,4);
  science(path,storage_backend::chain,1,1,1);CHECK(!unlink(path)&&!rmdir(directory));
  if(!failures)puts("independent ORIGINAL pre5/2/2, fresh4 and inner3 separation, raw-DP patience and owned CURRENT science pass");return failures?1:0;}
